// SPDX-License-Identifier: GPL-3.0-or-later
#include "EditorWindow.h"

#include "game_files.h"

#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

#include <algorithm>
#include <cmath>
#include <system_error>
#include <utility>

namespace fs = std::filesystem;

namespace zg::editor {
namespace {

constexpr double kMinZoom = 0.2;
constexpr double kMaxZoom = 4;
constexpr float kPanelWidth = 330;
constexpr float kPropertiesHeight = 170;
constexpr float kTileSide = 88; // in the palette
constexpr const char* kNoRoom = "Un personnage doit être sur une case libre, où l'on peut marcher.";
constexpr const char* kTestMap = "_essai"; // the names in "_" are not listed

// In the order of cTypeTileName.
constexpr std::array<const char*, 7> kGroups{"Nature", "Architecture", "Transitions", "Nature",
                                             "Objets", "Murs",         "Architecture"};

constexpr ImGuiWindowFlags kPanel = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                                    ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar |
                                    ImGuiWindowFlags_NoBringToFrontOnFocus;

std::string utf8(const fs::path& path) {
    const std::u8string text = path.u8string();
    return {text.begin(), text.end()};
}

fs::path gameLevelsFolder() {
    return findDataFile("Levels/new.niv").parent_path();
}

const char* label(Layer layer) {
    switch (layer) {
    case Layer::Ground:
        return "Sols";
    case Layer::Scenery:
        return "Décors";
    default:
        return "Personnages";
    }
}

} // namespace

EditorWindow::EditorWindow(SDL_Window* window, SDL_Renderer* renderer, const TileCatalog& catalog)
    : window_(window), renderer_(renderer), catalog_(catalog), document_(catalog),
      canvas_(renderer) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.Fonts->AddFontDefaultVector();
    ImGui::StyleColorsDark();
    ImGui::GetStyle().FontSizeBase = 16;
    ImGui_ImplSDL3_InitForSDLRenderer(window_, renderer_);
    ImGui_ImplSDLRenderer3_Init(renderer_);

    for (const Layer layer : {Layer::Ground, Layer::Scenery}) {
        const auto& tiles = catalog_.tiles();
        const auto first = std::ranges::find(tiles, layer, &Tile::layer);
        tiles_[layer == Layer::Ground ? 0 : 1] = first == tiles.end() ? nullptr : &*first;
    }
    tiles_[2] = &catalog_.character(CharacterKind::Hero);
    std::string error;
    document_.create("carte", newWidth_, newHeight_, error);
    show(Dialog::Open);
}

EditorWindow::~EditorWindow() {
    SDL_DestroyProcess(game_);
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
}

void EditorWindow::handleEvent(const SDL_Event& event) {
    ImGui_ImplSDL3_ProcessEvent(&event);
    if (event.type == SDL_EVENT_QUIT) {
        ifSaved([this] { finished_ = true; });
    } else if (event.type == SDL_EVENT_PINCH_UPDATE) {
        pinch_ *= event.pinch.scale;
    }
}

void EditorWindow::frame() {
    if (game_ != nullptr && SDL_WaitProcess(game_, false, nullptr)) {
        SDL_DestroyProcess(game_);
        game_ = nullptr;
    }
    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    drawMenus();
    drawTools();
    drawPalette();
    drawProperties();
    drawStatus();
    drawMap();
    drawDialogs();
    shortcuts();
    ImGui::Render();

    const std::string title = (document_.modified() ? "* " : "") + document_.map().name.str() +
                              " - Éditeur de cartes ZeGame";
    if (title != title_) {
        title_ = title;
        SDL_SetWindowTitle(window_, title_.c_str());
    }

    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, SDL_ALPHA_OPAQUE);
    SDL_RenderClear(renderer_);
    if (sceneRevision_ != document_.revision()) {
        scene_ = buildScene(document_, catalog_);
        sceneRevision_ = document_.revision();
    }
    std::optional<Sprite> ghost;
    if (mouseOnMap_ && dialog_ == Dialog::None) {
        const Tile* tile = nullptr;
        Square square = mouse_;
        if (tool_ == Tool::Place && !pressed_) {
            tile = brush();
        } else if (tool_ == Tool::Select && pressed_ && selected_ && !(*pressed_ == mouse_)) {
            const Square from = squareOf(*selected_);
            tile = tileOf(*selected_);
            square = {from.u + mouse_.u - pressed_->u, from.v + mouse_.v - pressed_->v};
        }
        if (tile != nullptr) {
            ghost = spriteOf(*tile, square.u, square.v);
        }
    }
    MapCanvas::Options options;
    options.ground = showGround_;
    options.scenery = showScenery_;
    options.characters = showCharacters_;
    options.ghost = ghost ? &*ghost : nullptr;
    const ImVec2 density = ImGui::GetIO().DisplayFramebufferScale;
    const SDL_FRect area{area_.x * density.x, area_.y * density.y, area_.w * density.x,
                         area_.h * density.y};
    canvas_.draw(scene_, area, corner_, zoom_ * density.x, options);
    // ImGui works in points: on a Retina screen, it leaves their conversion to the renderer.
    SDL_SetRenderScale(renderer_, density.x, density.y);
    ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer_);
    SDL_SetRenderScale(renderer_, 1, 1);
}

// Panels //////////////////////////////////////////////////////////////////////////////////////////

void EditorWindow::drawMenus() {
    if (!ImGui::BeginMainMenuBar()) {
        return;
    }
    if (ImGui::BeginMenu("Fichier")) {
        if (ImGui::MenuItem("Nouvelle carte...", "Ctrl+N")) {
            ifSaved([this] { show(Dialog::New); });
        }
        if (ImGui::MenuItem("Ouvrir...", "Ctrl+O")) {
            ifSaved([this] { show(Dialog::Open); });
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Enregistrer", "Ctrl+S")) {
            save();
        }
        if (ImGui::MenuItem("Enregistrer sous...")) {
            show(Dialog::SaveAs);
        }
        if (ImGui::MenuItem("Montrer le dossier de mes cartes")) {
            std::error_code error;
            fs::create_directories(playerLevelsFolder(), error);
            SDL_OpenURL(("file://" + utf8(fs::absolute(playerLevelsFolder(), error))).c_str());
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Quitter")) {
            ifSaved([this] { finished_ = true; });
        }
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Édition")) {
        if (ImGui::MenuItem("Annuler", "Ctrl+Z", false, document_.canUndo())) {
            undo();
        }
        if (ImGui::MenuItem("Rétablir", "Ctrl+Maj+Z", false, document_.canRedo())) {
            redo();
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Supprimer", "Suppr", false, selected_.has_value())) {
            removeSelection();
        }
        if (ImGui::MenuItem("Remplir les cases vides avec le sol choisi", nullptr, false,
                            tiles_[0] != nullptr)) {
            tell(std::to_string(document_.fill(*tiles_[0])) + " sols placés.");
        }
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Affichage")) {
        ImGui::MenuItem("Sols", nullptr, &showGround_);
        ImGui::MenuItem("Décors", nullptr, &showScenery_);
        ImGui::MenuItem("Personnages", nullptr, &showCharacters_);
        ImGui::MenuItem("Grille", "G", &showGrid_);
        ImGui::MenuItem("Cases où l'on ne passe pas", "B", &showBlocked_);
        ImGui::Separator();
        if (ImGui::MenuItem("Taille réelle", "1")) {
            zoomAt({area_.x + area_.w / 2, area_.y + area_.h / 2}, 1);
        }
        if (ImGui::MenuItem("Toute la carte", "0")) {
            centre();
        }
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Aide")) {
        if (ImGui::MenuItem("Souris et raccourcis")) {
            show(Dialog::Help);
        }
        ImGui::EndMenu();
    }
    area_.y = ImGui::GetWindowSize().y;
    ImGui::EndMainMenuBar();
}

void EditorWindow::drawTools() {
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(ImVec2(0, area_.y));
    ImGui::SetNextWindowSize(ImVec2(display.x, ImGui::GetFrameHeight() + 16));
    ImGui::Begin("Outils", nullptr, kPanel | ImGuiWindowFlags_NoScrollbar);
    const auto tool = [this](const char* name, Tool value, const char* help) {
        if (ImGui::RadioButton(name, tool_ == value)) {
            choose(value);
        }
        ImGui::SetItemTooltip("%s", help);
        ImGui::SameLine();
    };
    tool("Sélectionner", Tool::Select, "Cliquer un objet, ou le tirer pour le déplacer (V)");
    tool("Placer", Tool::Place, "Cliquer pour placer, tirer pour peindre (P)");
    tool("Effacer", Tool::Erase, "Cliquer ou tirer pour supprimer (E)");
    ImGui::TextDisabled("|");
    ImGui::SameLine();
    ImGui::BeginDisabled(!document_.canUndo());
    if (ImGui::Button("Annuler")) {
        undo();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!document_.canRedo());
    if (ImGui::Button("Rétablir")) {
        redo();
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::TextDisabled("|");
    ImGui::SameLine();
    const SDL_FPoint middle{area_.x + area_.w / 2, area_.y + area_.h / 2};
    if (ImGui::Button("-", ImVec2(ImGui::GetFrameHeight(), 0))) {
        zoomAt(middle, zoom_ / 1.25);
    }
    ImGui::SameLine();
    ImGui::Text("%3.0f %%", zoom_ * 100);
    ImGui::SameLine();
    if (ImGui::Button("+", ImVec2(ImGui::GetFrameHeight(), 0))) {
        zoomAt(middle, zoom_ * 1.25);
    }
    ImGui::SameLine();
    ImGui::TextDisabled("|");
    ImGui::SameLine();
    if (ImGui::Button("Tester la carte (F5)")) {
        tryMap();
    }
    ImGui::SetItemTooltip("Lance le jeu, le héros à son départ");
    ImGui::SameLine();
    if (ImGui::Button("Tester ici (Maj+F5)")) {
        tryMap(true);
    }
    ImGui::SetItemTooltip("Lance le jeu, le héros au milieu de ce qui est affiché");
    area_.x = 0;
    area_.y += ImGui::GetWindowSize().y;
    area_.w = std::max(1.0f, display.x - kPanelWidth);
    area_.h = std::max(1.0f, display.y - area_.y - ImGui::GetFrameHeight() - 8);
    ImGui::End();
}

void EditorWindow::drawPalette() {
    ImGui::SetNextWindowPos(ImVec2(area_.x + area_.w, area_.y));
    ImGui::SetNextWindowSize(ImVec2(kPanelWidth, std::max(1.0f, area_.h - kPropertiesHeight)));
    ImGui::Begin("Palette", nullptr, kPanel);
    for (const Layer layer : {Layer::Scenery, Layer::Ground, Layer::Characters}) {
        if (ImGui::RadioButton(label(layer), layer_ == layer)) {
            layer_ = layer;
            selected_.reset();
        }
        ImGui::SetItemTooltip("Les outils ne touchent qu'à ce calque");
        if (layer != Layer::Characters) {
            ImGui::SameLine();
        }
    }
    if (layer_ == Layer::Characters) {
        ImGui::Separator();
        drawCharacters();
        ImGui::End();
        return;
    }
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##filtre", "Chercher", filter_.data(), filter_.size());
    if (layer_ == Layer::Ground) {
        ImGui::Checkbox("Remplacer le sol déjà placé", &replaceGround_);
    }
    ImGui::Separator();
    if (ImGui::BeginChild("tuiles")) {
        drawTiles(layer_);
    }
    ImGui::EndChild();
    ImGui::End();
}

void EditorWindow::drawTiles(Layer layer) {
    const Tile*& chosen = tiles_[layer == Layer::Ground ? 0 : 1];
    const std::string filter = pakKey(filter_.data());
    int group = -1;
    int column = 0;
    const int columns =
        std::max(1, static_cast<int>(ImGui::GetContentRegionAvail().x /
                                     (kTileSide + ImGui::GetStyle().ItemSpacing.x)));
    for (const Tile& tile : catalog_.tiles()) {
        if (tile.layer() != layer || pakKey(tile.name).find(filter) == std::string::npos) {
            continue;
        }
        if (tile.group != group) {
            group = tile.group;
            column = 0;
            ImGui::SeparatorText(kGroups[static_cast<std::size_t>(group)]);
        }
        if (column++ % columns != 0) {
            ImGui::SameLine();
        }
        if (drawTile(tile, chosen == &tile)) {
            chosen = &tile;
            choose(Tool::Place);
        }
        ImGui::SetItemTooltip("%s, %zu case%s", tile.name.c_str(), tile.squares.size(),
                              tile.squares.size() > 1 ? "s" : "");
    }
    if (group < 0) {
        ImGui::TextDisabled("Rien de ce nom.");
    }
}

void EditorWindow::drawCharacters() {
    ImGui::TextWrapped("Le héros commence la partie sur sa case. Les ogres se promènent, les "
                       "autres restent sur place.");
    ImGui::Spacing();
    const int columns =
        std::max(1, static_cast<int>(ImGui::GetContentRegionAvail().x /
                                     (kTileSide + ImGui::GetStyle().ItemSpacing.x)));
    int column = 0;
    for (const Tile& character : catalog_.characters()) {
        if (column++ % columns != 0) {
            ImGui::SameLine();
        }
        if (drawTile(character, brush() == &character)) {
            choose(Tool::Place, &character);
        }
        ImGui::SetItemTooltip("%s", character.name.c_str());
    }
}

bool EditorWindow::drawTile(const Tile& tile, bool chosen) {
    ImGui::PushID(tile.number);
    ImGui::BeginGroup();
    const ImVec2 from = ImGui::GetCursorScreenPos();
    const bool clicked =
        ImGui::Selectable("##tuile", chosen && tool_ == Tool::Place, 0,
                          ImVec2(kTileSide, kTileSide + ImGui::GetTextLineHeightWithSpacing()));
    if (ImGui::IsItemVisible()) {
        const auto width = static_cast<float>(tile.width);
        const auto height = static_cast<float>(tile.height);
        const float scale = std::min({1.0f, (kTileSide - 6) / width, (kTileSide - 6) / height});
        const ImVec2 at(from.x + (kTileSide - width * scale) / 2,
                        from.y + (kTileSide - height * scale) / 2);
        ImDrawList* list = ImGui::GetWindowDrawList();
        list->AddImage(
            static_cast<ImTextureID>(reinterpret_cast<std::uintptr_t>(canvas_.picture(tile))), at,
            ImVec2(at.x + width * scale, at.y + height * scale));
        list->PushClipRect(
            from,
            ImVec2(from.x + kTileSide, from.y + kTileSide + ImGui::GetTextLineHeightWithSpacing()),
            true);
        list->AddText(ImVec2(from.x, from.y + kTileSide), ImGui::GetColorU32(ImGuiCol_Text),
                      tile.name.c_str());
        list->PopClipRect();
    }
    ImGui::EndGroup();
    ImGui::PopID();
    return clicked;
}

void EditorWindow::drawProperties() {
    ImGui::SetNextWindowPos(ImVec2(area_.x + area_.w, area_.y + area_.h - kPropertiesHeight));
    ImGui::SetNextWindowSize(ImVec2(kPanelWidth, kPropertiesHeight));
    ImGui::Begin("Propriétés", nullptr, kPanel);
    if (selected_ && layer_ == Layer::Characters) {
        const Square square = squareOf(*selected_);
        ImGui::Text("%s, case %d, %d", tileOf(*selected_)->name.c_str(), square.u, square.v);
        if (ImGui::Button("Supprimer")) {
            removeSelection();
        }
    } else if (selected_) {
        const MapObject& object = document_.map().objects[*selected_];
        const Tile* tile = catalog_.find(object.tile);
        ImGui::Text("%s, case %d, %d", tile != nullptr ? tile->name.c_str() : "?", object.u,
                    object.v);
        if (object.style == 1) { // GAMEOBJECT_FIXED
            ImGui::Text("Identifiant %d", object.id);
        }
        if (object.script != 0) {
            ImGui::Text("Script %d", object.script);
        }
        if (ImGui::Button("Supprimer")) {
            removeSelection();
        }
    } else {
        const MapFile& map = document_.map();
        ImGui::Text("Carte %s", map.name.str().c_str());
        ImGui::Text("%d x %d cases", map.width, map.height);
        ImGui::Text("%zu objets, %zu zones", map.objects.size(), map.zones.size());
        ImGui::Text("%zu personnage%s", map.characters.size(),
                    map.characters.size() > 1 ? "s" : "");
        if (!document_.hero()) {
            ImGui::TextWrapped("Le départ du héros n'est pas choisi.");
        }
    }
    ImGui::End();
}

void EditorWindow::drawStatus() {
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(ImVec2(0, area_.y + area_.h));
    ImGui::SetNextWindowSize(ImVec2(display.x, std::max(1.0f, display.y - area_.y - area_.h)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8, 4));
    ImGui::Begin("État", nullptr, kPanel | ImGuiWindowFlags_NoScrollbar);
    if (mouseOnMap_) {
        ImGui::Text("Case %d, %d", mouse_.u, mouse_.v);
    } else {
        ImGui::TextUnformatted("Hors de la carte");
    }
    ImGui::SameLine(190);
    ImGui::TextUnformatted(message_.c_str());
    ImGui::End();
    ImGui::PopStyleVar();
}

// Map /////////////////////////////////////////////////////////////////////////////////////////////

Point EditorWindow::mapPoint(SDL_FPoint screen) const {
    return {corner_.x + (screen.x - area_.x) / zoom_, corner_.y + (screen.y - area_.y) / zoom_};
}

ImVec2 EditorWindow::screenPoint(double u, double v) const {
    const SDL_FPoint point = onScreen(u, v);
    return {point.x, point.y};
}

SDL_FPoint EditorWindow::onScreen(double u, double v) const {
    const Point point = toPixels(u, v);
    return {static_cast<float>(area_.x + (point.x - corner_.x) * zoom_),
            static_cast<float>(area_.y + (point.y - corner_.y) * zoom_)};
}

void EditorWindow::zoomAt(SDL_FPoint point, double zoom) {
    const Point fixed = mapPoint(point);
    zoom_ = std::clamp(zoom, kMinZoom, kMaxZoom);
    if (std::abs(zoom_ - 1) < 0.02) {
        zoom_ = 1; // sharp pixels
    }
    corner_ = {fixed.x - (point.x - area_.x) / zoom_, fixed.y - (point.y - area_.y) / zoom_};
}

void EditorWindow::look(double u, double v, double zoom) {
    zoom_ = zoom;
    const Point point = toPixels(u, v);
    corner_ = {point.x - area_.w / 2 / zoom_, point.y - area_.h / 2 / zoom_};
    centring_ = false;
}

void EditorWindow::centre() {
    const MapFile& map = document_.map();
    const Point right = toPixels(map.width, 0);
    const Point left = toPixels(0, map.height);
    const Point bottom = toPixels(map.width, map.height);
    const double zoom = std::min(area_.w / (right.x - left.x), area_.h / bottom.y);
    look(map.width / 2.0, map.height / 2.0, std::clamp(zoom, kMinZoom, 1.0));
}

void EditorWindow::drawMap() {
    if (centring_ && area_.w > 1) {
        centre();
    }
    ImGui::SetNextWindowPos(ImVec2(area_.x, area_.y));
    ImGui::SetNextWindowSize(ImVec2(area_.w, area_.h));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
    ImGui::Begin("Carte", nullptr,
                 kPanel | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar |
                     ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::InvisibleButton("carte", ImVec2(area_.w, area_.h),
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight |
                               ImGuiButtonFlags_MouseButtonMiddle);
    useMouse(ImGui::IsItemHovered());
    drawOverlays();
    ImGui::End();
    ImGui::PopStyleVar(2);
}

void EditorWindow::useMouse(bool hovered) {
    const ImGuiIO& io = ImGui::GetIO();
    const SDL_FPoint at{io.MousePos.x, io.MousePos.y};
    const double pinch = std::exchange(pinch_, 1.0);
    if (hovered) {
        if (io.KeyCtrl && io.MouseWheel != 0) {
            zoomAt(at, zoom_ * std::pow(1.25, io.MouseWheel));
        } else if (pinch != 1) {
            zoomAt(at, zoom_ * pinch);
        } else {
            corner_.x -= io.MouseWheelH * 60 / zoom_;
            corner_.y -= io.MouseWheel * 60 / zoom_;
        }
    }
    if (ImGui::IsItemActive() && (ImGui::IsMouseDragging(ImGuiMouseButton_Right, 0) ||
                                  ImGui::IsMouseDragging(ImGuiMouseButton_Middle, 0))) {
        corner_.x -= io.MouseDelta.x / zoom_;
        corner_.y -= io.MouseDelta.y / zoom_;
    }

    const Point pixel = mapPoint(at);
    const Point square = toSquares(pixel.x, pixel.y);
    mouse_ = {static_cast<int>(std::floor(square.x)), static_cast<int>(std::floor(square.y))};
    mouseOnMap_ = (hovered || pressed_) && document_.inside(mouse_.u, mouse_.v);

    if (hovered && !pressed_ && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        message_.clear();
        pressed_ = last_ = mouse_;
        document_.beginStroke();
        if (tool_ == Tool::Select) {
            selected_ = itemUnderMouse();
        } else {
            apply(mouse_, false);
        }
    }
    if (!pressed_) {
        return;
    }
    if (tool_ != Tool::Select) {
        // A fast mouse jumps over some squares.
        const int steps = std::max(std::abs(mouse_.u - last_.u), std::abs(mouse_.v - last_.v));
        const Square from = last_;
        for (int i = 1; i <= steps; ++i) {
            apply({from.u + (mouse_.u - from.u) * i / steps,
                   from.v + (mouse_.v - from.v) * i / steps},
                  true);
        }
        last_ = mouse_;
    }
    if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        return;
    }
    if (tool_ == Tool::Select && selected_ && !(*pressed_ == mouse_)) {
        const Square from = squareOf(*selected_);
        const Square to{from.u + mouse_.u - pressed_->u, from.v + mouse_.v - pressed_->v};
        if (layer_ == Layer::Characters) {
            if (!document_.moveCharacter(*selected_, to.u, to.v)) {
                tell(kNoRoom);
            }
        } else if (!document_.move(*selected_, to.u, to.v, io.KeyShift)) {
            tell("L'objet ne tient pas ici. Maj permet de le superposer en partie à un autre.");
        }
    }
    document_.endStroke();
    pressed_.reset();
}

void EditorWindow::apply(Square square, bool dragging) {
    if (tool_ == Tool::Place) {
        placeAt(square, dragging);
        return;
    }
    std::optional<std::size_t> item;
    if (!dragging) {
        item = itemUnderMouse();
    } else if (layer_ == Layer::Characters) {
        item = document_.characterAt(square.u, square.v);
    } else {
        item = document_.objectAt(layer_, square.u, square.v);
    }
    if (item) {
        removeItem(*item);
        selected_.reset();
    }
}

const Tile* EditorWindow::tileOf(std::size_t item) const {
    return layer_ == Layer::Characters ? &catalog_.character(document_.map().characters[item].kind)
                                       : catalog_.find(document_.map().objects[item].tile);
}

EditorWindow::Square EditorWindow::squareOf(std::size_t item) const {
    if (layer_ == Layer::Characters) {
        const MapCharacter& character = document_.map().characters[item];
        return {character.u, character.v};
    }
    const MapObject& object = document_.map().objects[item];
    return {object.u, object.v};
}

void EditorWindow::removeItem(std::size_t item) {
    if (layer_ == Layer::Characters) {
        document_.removeCharacter(item);
    } else {
        document_.remove(item);
    }
}

void EditorWindow::placeAt(Square square, bool dragging) {
    const Tile* tile = brush();
    if (tile == nullptr) {
        return;
    }
    if (layer_ == Layer::Characters) { // one for each click
        if (!dragging && !document_.placeCharacter(static_cast<CharacterKind>(tile->number),
                                                   square.u, square.v)) {
            tell(kNoRoom);
        }
        return;
    }
    PlaceMode mode = PlaceMode::Free;
    if (layer_ == Layer::Ground && replaceGround_) {
        mode = PlaceMode::Replace;
    } else if (ImGui::GetIO().KeyShift && !dragging) {
        mode = PlaceMode::Overlap;
    }
    if (dragging && mode == PlaceMode::Replace) {
        // A large tile would replace the one that was just placed next to it.
        for (const Tile::Square& part : tile->squares) {
            const auto under = document_.objectAt(layer_, square.u + part.u, square.v + part.v);
            if (under && document_.map().objects[*under].tile == tile->number) {
                return;
            }
        }
    }
    const Placement placement = document_.placement(*tile, square.u, square.v);
    if (document_.place(*tile, square.u, square.v, mode) || dragging) {
        selected_.reset();
        return;
    }
    switch (placement) {
    case Placement::Outside:
        tell("Une partie de l'objet serait hors de la carte.");
        break;
    case Placement::Occupied:
        tell("La case est prise : effacez d'abord l'autre objet.");
        break;
    default:
        tell("Un autre objet gêne. Maj + clic les superpose en partie.");
        break;
    }
}

std::optional<std::size_t> EditorWindow::itemUnderMouse() const {
    if (layer_ == Layer::Ground) {
        return document_.objectAt(layer_, mouse_.u, mouse_.v);
    }
    // What is seen, not the square: the top of a tree is far above it.
    const ImVec2 at = ImGui::GetIO().MousePos;
    const Point point = mapPoint({at.x, at.y});
    const int x = static_cast<int>(std::floor(point.x));
    const int y = static_cast<int>(std::floor(point.y));
    for (auto sprite = scene_.scenery.rbegin(); sprite != scene_.scenery.rend(); ++sprite) {
        const int item = layer_ == Layer::Characters ? sprite->character : sprite->object;
        if (item < 0) {
            continue;
        }
        const int dx = x - sprite->x;
        const int dy = y - sprite->y;
        if (dx < 0 || dy < 0 || dx >= sprite->width || dy >= sprite->height) {
            continue;
        }
        const std::size_t pixel = static_cast<std::size_t>(sprite->top + dy) *
                                      static_cast<std::size_t>(sprite->tile->width) +
                                  static_cast<std::size_t>(sprite->left + dx);
        if (sprite->tile->pixels[pixel] >> 24 == 0xFF) {
            return static_cast<std::size_t>(item);
        }
    }
    // Between the feet, the square of the character is as good.
    return layer_ == Layer::Characters ? document_.characterAt(mouse_.u, mouse_.v) : std::nullopt;
}

void EditorWindow::drawOverlays() {
    ImDrawList* list = ImGui::GetWindowDrawList();
    const MapFile& map = document_.map();
    const auto diamond = [&](int u, int v, ImU32 colour, bool filled) {
        const std::array<ImVec2, 4> points{screenPoint(u, v), screenPoint(u + 1, v),
                                           screenPoint(u + 1, v + 1), screenPoint(u, v + 1)};
        if (filled) {
            list->AddQuadFilled(points[0], points[1], points[2], points[3], colour);
        } else {
            list->AddQuad(points[0], points[1], points[2], points[3], colour, 2);
        }
    };
    const auto footprint = [&](const Tile& tile, int u, int v, ImU32 colour, bool filled) {
        for (const Tile::Square& part : tile.squares) {
            diamond(u + part.u, v + part.v, colour, filled);
        }
    };

    if (showBlocked_) {
        for (int u = 0; u < map.width; ++u) {
            for (int v = 0; v < map.height; ++v) {
                const SDL_FPoint at = onScreen(u + 0.5, v + 0.5);
                if (at.x >= area_.x - 80 && at.x <= area_.x + area_.w + 80 &&
                    at.y >= area_.y - 40 && at.y <= area_.y + area_.h + 40 &&
                    !document_.accessible(u, v)) {
                    diamond(u, v, IM_COL32(255, 60, 40, 90), true);
                }
            }
        }
    }
    if (showGrid_) {
        const ImU32 colour = IM_COL32(255, 255, 255, 50);
        for (int u = 0; u <= map.width; ++u) {
            list->AddLine(screenPoint(u, 0), screenPoint(u, map.height), colour);
        }
        for (int v = 0; v <= map.height; ++v) {
            list->AddLine(screenPoint(0, v), screenPoint(map.width, v), colour);
        }
    }
    list->AddQuad(screenPoint(0, 0), screenPoint(map.width, 0), screenPoint(map.width, map.height),
                  screenPoint(0, map.height), IM_COL32(255, 200, 80, 180), 1.5f);

    if (layer_ == Layer::Characters) { // even behind a house
        for (const MapCharacter& character : map.characters) {
            diamond(character.u, character.v,
                    character.kind == CharacterKind::Hero ? IM_COL32(80, 220, 80, 255)
                                                          : IM_COL32(120, 180, 255, 255),
                    false);
        }
    }
    if (selected_) {
        const Square square = squareOf(*selected_);
        if (const Tile* tile = tileOf(*selected_)) {
            footprint(*tile, square.u, square.v, IM_COL32(255, 230, 0, 255), false);
        }
    }
    if (!mouseOnMap_) {
        return;
    }
    const Tile* tile = brush();
    if (tool_ == Tool::Place && layer_ == Layer::Characters) {
        const bool free =
            document_.accessible(mouse_.u, mouse_.v) && !document_.characterAt(mouse_.u, mouse_.v);
        diamond(mouse_.u, mouse_.v, free ? IM_COL32(80, 220, 80, 90) : IM_COL32(240, 50, 40, 110),
                true);
    } else if (tool_ == Tool::Place && tile != nullptr) {
        const Placement placement = document_.placement(*tile, mouse_.u, mouse_.v);
        const bool replaced = layer_ == Layer::Ground && replaceGround_;
        ImU32 colour = IM_COL32(80, 220, 80, 90);
        if (placement == Placement::Outside || (placement == Placement::Occupied && !replaced)) {
            colour = IM_COL32(240, 50, 40, 110);
        } else if (placement != Placement::Free) {
            colour = IM_COL32(255, 170, 40, 100);
        }
        footprint(*tile, mouse_.u, mouse_.v, colour, true);
    } else {
        diamond(mouse_.u, mouse_.v, IM_COL32(255, 255, 255, 160), false);
    }
}

// Dialogs /////////////////////////////////////////////////////////////////////////////////////////

void EditorWindow::show(Dialog dialog) {
    dialog_ = dialog;
    dialogOpening_ = true;
    dialogError_.clear();
    overwrite_ = false;
    if (dialog == Dialog::Open || dialog == Dialog::SaveAs) {
        listMaps();
    }
    if (dialog == Dialog::SaveAs || dialog == Dialog::New) {
        const std::string name = path_.empty() ? "" : document_.map().name.str();
        name_.fill('\0');
        if (dialog == Dialog::SaveAs) {
            std::ranges::copy(name, name_.begin());
        }
    }
}

void EditorWindow::ifSaved(std::function<void()> action) {
    if (!document_.modified()) {
        action();
        return;
    }
    afterSaving_ = std::move(action);
    show(Dialog::Unsaved);
}

void EditorWindow::drawDialogs() {
    if (dialog_ == Dialog::None) {
        return;
    }
    constexpr const char* kId = "Éditeur de cartes";
    if (std::exchange(dialogOpening_, false)) {
        ImGui::OpenPopup(kId);
    }
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(ImVec2(display.x / 2, display.y / 2), ImGuiCond_Always,
                            ImVec2(0.5f, 0.5f));
    if (!ImGui::BeginPopupModal(kId, nullptr,
                                ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove |
                                    ImGuiWindowFlags_NoSavedSettings)) {
        return;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        dialog_ = Dialog::None;
    }
    switch (dialog_) {
    case Dialog::New:
        drawNew();
        break;
    case Dialog::Open:
        drawOpen();
        break;
    case Dialog::SaveAs:
        drawSaveAs();
        break;
    case Dialog::Unsaved:
        drawUnsaved();
        break;
    case Dialog::Help:
        ImGui::TextUnformatted("Défilement ou clic droit tiré : parcourir la carte\n"
                               "Ctrl (Cmd sur Mac) + défilement, + et - : zoom\n"
                               "V, P, E : sélectionner, placer, effacer\n"
                               "Clic tiré : peindre, effacer ou déplacer un objet\n"
                               "Maj + clic : superposer en partie deux décors\n"
                               "Suppr : supprimer l'objet sélectionné\n"
                               "G : grille, B : cases où l'on ne passe pas\n"
                               "1 : taille réelle, 0 : toute la carte\n"
                               "F5 : tester la carte, le héros à son départ\n"
                               "Maj + F5 : la tester, le héros au milieu de l'écran\n\n"
                               "Sur Mac, Cmd remplace Ctrl dans les raccourcis.");
        if (ImGui::Button("Fermer")) {
            dialog_ = Dialog::None;
        }
        break;
    case Dialog::None:
        break;
    }
    if (!dialogError_.empty() && dialog_ != Dialog::None) {
        ImGui::TextColored(ImVec4(1, 0.5f, 0.4f, 1), "%s", dialogError_.c_str());
    }
    if (dialog_ == Dialog::None) {
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void EditorWindow::drawNew() {
    ImGui::SeparatorText("Nouvelle carte");
    ImGui::SetNextItemWidth(200);
    ImGui::InputInt("Largeur, en cases", &newWidth_, 5, 20);
    ImGui::SetNextItemWidth(200);
    ImGui::InputInt("Hauteur, en cases", &newHeight_, 5, 20);
    ImGui::Checkbox("Recouvrir d'herbe", &newGrass_);
    if (ImGui::Button("Créer")) {
        std::string error;
        if (document_.create("sans-nom", newWidth_, newHeight_, error)) {
            if (newGrass_) {
                document_.beginStroke();
                for (const char* name : {"solherblo", "1tilesolherb"}) { // then the small gaps
                    if (const Tile* tile = catalog_.find(std::string_view(name))) {
                        document_.fill(*tile);
                    }
                }
                document_.endStroke();
            }
            document_.placeCharacter(CharacterKind::Hero, newWidth_ / 2, newHeight_ / 2);
            afterLoading({});
            dialog_ = Dialog::None;
        } else {
            dialogError_ = error;
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Annuler")) {
        dialog_ = Dialog::None;
    }
}

void EditorWindow::drawOpen() {
    fs::path chosen;
    const auto list = [&](const std::vector<LevelFile>& maps) {
        for (const LevelFile& map : maps) {
            ImGui::PushID(&map);
            if (ImGui::Selectable(map.name.c_str(), false, ImGuiSelectableFlags_NoAutoClosePopups,
                                  ImVec2(360, 0))) {
                chosen = map.path;
            }
            ImGui::PopID();
        }
    };
    ImGui::SeparatorText("Mes cartes");
    if (ownMaps_.empty()) {
        ImGui::TextDisabled("Aucune pour l'instant");
    } else {
        const float height = ImGui::GetTextLineHeightWithSpacing() *
                             static_cast<float>(std::min<std::size_t>(ownMaps_.size() + 1, 12));
        if (ImGui::BeginChild("miennes", ImVec2(380, height))) {
            list(ownMaps_);
        }
        ImGui::EndChild();
    }
    ImGui::SeparatorText("Cartes du jeu");
    ImGui::TextDisabled("Vos changements s'enregistrent dans une copie.");
    list(gameMaps_);
    ImGui::Separator();
    if (ImGui::Button("Nouvelle carte")) {
        show(Dialog::New);
        dialogOpening_ = false; // the same window
    }
    ImGui::SameLine();
    if (ImGui::Button("Annuler")) {
        dialog_ = Dialog::None;
    }
    if (!chosen.empty()) {
        std::string error;
        if (document_.open(chosen, error)) {
            afterLoading(chosen);
            dialog_ = Dialog::None;
        } else {
            dialogError_ = error;
        }
    }
}

void EditorWindow::drawSaveAs() {
    ImGui::SeparatorText("Enregistrer la carte");
    if (ImGui::IsWindowAppearing()) {
        ImGui::SetKeyboardFocusHere();
    }
    ImGui::SetNextItemWidth(240);
    bool confirmed =
        ImGui::InputText("Nom", name_.data(), 15, ImGuiInputTextFlags_EnterReturnsTrue);
    if (ImGui::IsItemEdited()) {
        overwrite_ = false;
        dialogError_.clear();
    }
    confirmed = ImGui::Button(overwrite_ ? "Remplacer" : "Enregistrer") || confirmed;
    ImGui::SameLine();
    if (ImGui::Button("Annuler")) {
        dialog_ = Dialog::None;
        afterSaving_ = nullptr;
        return;
    }
    if (!confirmed) {
        return;
    }
    const std::string name = name_.data();
    const auto taken = [&](const std::vector<LevelFile>& maps) {
        const auto found = std::ranges::find_if(
            maps, [&](const LevelFile& map) { return pakKey(map.name) == pakKey(name); });
        return found == maps.end() ? fs::path() : found->path;
    };
    if (validMapName(name) && (name.front() == '_' || !taken(gameMaps_).empty())) {
        dialogError_ = name.front() == '_' ? "Le nom ne peut pas commencer par _."
                                           : "Ce nom est celui d'une carte du jeu.";
        return;
    }
    const fs::path existing = taken(ownMaps_);
    if (!existing.empty() && existing != path_ && !overwrite_) {
        dialogError_ = "Cette carte existe déjà.";
        overwrite_ = true;
        return;
    }
    if (saveTo(existing.empty() ? playerLevelsFolder() / (name + ".niv") : existing)) {
        dialog_ = Dialog::None;
        if (afterSaving_) {
            std::exchange(afterSaving_, nullptr)();
        }
    } else {
        dialogError_ = message_;
    }
}

void EditorWindow::drawUnsaved() {
    ImGui::Text("Enregistrer les changements de %s ?", document_.map().name.str().c_str());
    if (ImGui::Button("Enregistrer")) {
        dialog_ = Dialog::None;
        if (save()) { // otherwise it asks for a name, or tells what went wrong
            std::exchange(afterSaving_, nullptr)();
        }
        return;
    }
    ImGui::SameLine();
    if (ImGui::Button("Ne pas enregistrer")) {
        dialog_ = Dialog::None;
        std::exchange(afterSaving_, nullptr)();
        return;
    }
    ImGui::SameLine();
    if (ImGui::Button("Annuler")) {
        dialog_ = Dialog::None;
        afterSaving_ = nullptr;
    }
}

void EditorWindow::shortcuts() {
    if (dialog_ != Dialog::None || pressed_ || ImGui::GetIO().WantTextInput) {
        return;
    }
    // ImGui turns Ctrl into Cmd on macOS.
    const auto pressed = [](ImGuiKeyChord keys) {
        return ImGui::Shortcut(keys, ImGuiInputFlags_RouteGlobal);
    };
    if (pressed(ImGuiMod_Ctrl | ImGuiKey_N)) {
        ifSaved([this] { show(Dialog::New); });
    } else if (pressed(ImGuiMod_Ctrl | ImGuiKey_O)) {
        ifSaved([this] { show(Dialog::Open); });
    } else if (pressed(ImGuiMod_Ctrl | ImGuiKey_S)) {
        save();
    } else if (pressed(ImGuiMod_Ctrl | ImGuiKey_Z)) {
        undo();
    } else if (pressed(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_Z) ||
               pressed(ImGuiMod_Ctrl | ImGuiKey_Y)) {
        redo();
    } else if (pressed(ImGuiKey_Delete) || pressed(ImGuiKey_Backspace)) {
        removeSelection();
    } else if (pressed(ImGuiKey_F5)) {
        tryMap();
    } else if (pressed(ImGuiMod_Shift | ImGuiKey_F5)) {
        tryMap(true);
    } else if (pressed(ImGuiKey_V) || pressed(ImGuiKey_Escape)) {
        choose(Tool::Select);
    } else if (pressed(ImGuiKey_P)) {
        choose(Tool::Place);
    } else if (pressed(ImGuiKey_E)) {
        choose(Tool::Erase);
    } else if (pressed(ImGuiKey_G)) {
        showGrid_ = !showGrid_;
    } else if (pressed(ImGuiKey_B)) {
        showBlocked_ = !showBlocked_;
    }
    // By the character: these keys move from one keyboard to another.
    const SDL_FPoint middle{area_.x + area_.w / 2, area_.y + area_.h / 2};
    for (const ImWchar character : ImGui::GetIO().InputQueueCharacters) {
        switch (character) {
        case '+':
            zoomAt(middle, zoom_ * 1.25);
            break;
        case '-':
            zoomAt(middle, zoom_ / 1.25);
            break;
        case '1':
            zoomAt(middle, 1);
            break;
        case '0':
            centre();
            break;
        default:
            break;
        }
    }
}

// Actions /////////////////////////////////////////////////////////////////////////////////////////

void EditorWindow::choose(Tool tool, const Tile* tile) {
    tool_ = tool;
    if (tile != nullptr) {
        layer_ = tile->layer();
        tiles_[static_cast<std::size_t>(layer_) - 1] = tile;
    }
    if (tool != Tool::Select) {
        selected_.reset();
    }
}

void EditorWindow::open(const fs::path& path) {
    std::string error;
    if (document_.open(path, error)) {
        afterLoading(path);
        dialog_ = Dialog::None;
    } else {
        tell(error);
    }
}

void EditorWindow::afterLoading(const fs::path& path) {
    std::error_code error;
    const bool ofTheGame =
        !path.empty() && fs::equivalent(path.parent_path().empty() ? "." : path.parent_path(),
                                        gameLevelsFolder(), error);
    path_ = ofTheGame ? fs::path() : path;
    selected_.reset();
    pressed_.reset();
    centring_ = true;
    tell(ofTheGame ? "Carte du jeu : elle s'enregistrera sous un autre nom." : "");
}

void EditorWindow::listMaps() {
    ownMaps_ = levelsIn(playerLevelsFolder());
    gameMaps_ = levelsIn(gameLevelsFolder());
}

bool EditorWindow::save() {
    if (path_.empty()) {
        show(Dialog::SaveAs);
        return false;
    }
    return saveTo(path_);
}

bool EditorWindow::saveTo(const fs::path& path) {
    std::error_code ignored; // the save itself then fails
    fs::create_directories(path.parent_path(), ignored);
    std::string error;
    if (!document_.save(path, error)) {
        tell(error);
        return false;
    }
    path_ = path;
    tell("Carte enregistrée.");
    return true;
}

void EditorWindow::removeSelection() {
    if (selected_) {
        removeItem(*selected_);
        selected_.reset();
    }
}

void EditorWindow::undo() {
    document_.undo();
    selected_.reset();
}

void EditorWindow::redo() {
    document_.redo();
    selected_.reset();
}

// The square nearest to the middle of the view where the hero can stand.
std::optional<EditorWindow::Square> EditorWindow::startSquare() const {
    const Point pixel = mapPoint({area_.x + area_.w / 2, area_.y + area_.h / 2});
    const Point middle = toSquares(pixel.x, pixel.y);
    std::optional<Square> best;
    double nearest = 0;
    for (int u = 0; u < document_.map().width; ++u) {
        for (int v = 0; v < document_.map().height; ++v) {
            const double distance = std::hypot(u + 0.5 - middle.x, v + 0.5 - middle.y);
            if ((!best || distance < nearest) && document_.accessible(u, v)) {
                best = {u, v};
                nearest = distance;
            }
        }
    }
    return best;
}

bool EditorWindow::prepareTest(std::vector<std::string>& arguments, bool here) {
    const bool chosen = !here && document_.hero();
    const auto start = startSquare();
    if (!chosen && !start) {
        tell("Aucune case où poser le héros.");
        return false;
    }
    std::error_code ignored;
    fs::create_directories(playerLevelsFolder(), ignored);
    std::string error;
    const std::string file = std::string(kTestMap) + ".niv";
    if (!document_.saveCopy(playerLevelsFolder() / file, error)) {
        tell(error);
        return false;
    }
    arguments = {"--windowed", "--level", file, "--data",
                 utf8(fs::absolute(dataFolder(), ignored))};
    if (!chosen) {
        arguments.insert(arguments.end(),
                         {"--start", std::to_string(start->u) + "," + std::to_string(start->v)});
    }
    return true;
}

void EditorWindow::tryMap(bool here) {
    if (game_ != nullptr) {
        tell("Le jeu est déjà ouvert : fermez-le pour tester de nouveau.");
        return;
    }
    std::vector<std::string> arguments;
    if (!prepareTest(arguments, here)) {
        return;
    }
    const char* folder = SDL_GetBasePath();
#ifdef _WIN32
    const std::string program = std::string(folder != nullptr ? folder : "") + "zegame.exe";
#else
    const std::string program = std::string(folder != nullptr ? folder : "./") + "zegame";
#endif
    std::vector<const char*> command{program.c_str()};
    for (const std::string& argument : arguments) {
        command.push_back(argument.c_str());
    }
    command.push_back(nullptr);
    game_ = SDL_CreateProcess(command.data(), false);
    tell(game_ != nullptr ? "Le jeu démarre dans une autre fenêtre."
                          : std::string("Le jeu ne démarre pas : ") + SDL_GetError());
}

} // namespace zg::editor
