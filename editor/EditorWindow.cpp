// SPDX-License-Identifier: GPL-3.0-or-later
#include "EditorWindow.h"

#include "MapExchange.h"
#include "Programs.h"
#include "Scripts.h"
#include "game_files.h"

#ifdef __EMSCRIPTEN__
#include "WebPage.h"
#endif

#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <system_error>
#include <utility>

namespace fs = std::filesystem;

namespace zg::editor {
namespace {

constexpr double kMinZoom = 0.2;
constexpr double kMaxZoom = 4;
constexpr float kPanelWidth = 380;
constexpr float kHandle = 7;    // half of the side of those of a zone, in points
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
    case Layer::Characters:
        return "Personnages";
    default:
        return "Zones";
    }
}

// The names of the zones are in CP1252, as every text of the game. Only its characters that have
// the same number in Unicode can be typed.
int onlyLatin(ImGuiInputTextCallbackData* data) {
    return data->EventChar >= 0xA0 && data->EventChar <= 0xFF ? 0 : data->EventChar >= 0x7F;
}

std::string latinToCp1252(std::string_view text) {
    std::string result;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const auto byte = static_cast<unsigned char>(text[i]);
        if (byte >= 0xC2 && byte <= 0xC3 && i + 1 < text.size()) {
            const auto next = static_cast<unsigned char>(text[++i]);
            result += static_cast<char>((byte & 0x03) << 6 | (next & 0x3F));
        } else if (byte < 0x80) {
            result += text[i];
        }
    }
    return result;
}

std::string nameOf(const GroundZone& zone) {
    return cp1252ToUtf8(zone.name.str());
}

double rounded(double value, double step) {
    return std::round(value / step) * step;
}

// From corner to corner, or from the centre to the edge. In squares.
GroundZone zoneBetween(GroundZone::Shape shape, Point from, Point to) {
    GroundZone zone;
    zone.shape = shape;
    if (shape == GroundZone::Shape::Circle) {
        zone.geometry = {
            from.x * kSquareSide, from.y * kSquareSide,
            std::max(0.5, rounded(std::hypot(to.x - from.x, to.y - from.y), 0.5)) * kSquareSide, 0};
    } else {
        zone.geometry = {std::min(from.x, to.x) * kSquareSide, std::min(from.y, to.y) * kSquareSide,
                         std::abs(to.x - from.x) * kSquareSide,
                         std::abs(to.y - from.y) * kSquareSide};
    }
    return zone;
}

// By the character: these keys move from one keyboard to another, and need Shift on some.
char zoomKeyOf(const SDL_KeyboardEvent& event) {
    if ((event.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)) != 0) {
        return '\0';
    }
    for (const SDL_Keycode key :
         {SDL_GetKeyFromScancode(event.scancode, event.mod, false), event.key}) {
        switch (key) {
        case SDLK_PLUS:
        case SDLK_KP_PLUS:
            return '+';
        case SDLK_MINUS:
        case SDLK_KP_MINUS:
            return '-';
        case SDLK_1:
        case SDLK_KP_1:
            return '1';
        case SDLK_0:
        case SDLK_KP_0:
            return '0';
        default:
            break;
        }
    }
    return '\0';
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
    } else if (event.type == SDL_EVENT_KEY_DOWN) {
        if (const char key = zoomKeyOf(event.key)) {
            zoomKey_ = key;
        }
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
        } else if (tool_ == Tool::Select && layer_ != Layer::Zones && pressed_ && selected_ &&
                   !(*pressed_ == mouse_)) {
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
#ifdef __EMSCRIPTEN__ // a page has no folder to show, and its tab closes by itself
        ImGui::Separator();
        if (ImGui::MenuItem("Importer une carte...")) {
            chooseFiles();
        }
        if (ImGui::MenuItem("Télécharger la carte")) {
            download();
        }
#else
        if (ImGui::MenuItem("Montrer le dossier de mes cartes")) {
            std::error_code error;
            fs::create_directories(playerLevelsFolder(), error);
            SDL_OpenURL(("file://" + utf8(fs::absolute(playerLevelsFolder(), error))).c_str());
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Quitter")) {
            ifSaved([this] { finished_ = true; });
        }
#endif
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
        ImGui::MenuItem("Zones", nullptr, &showZones_);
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
        if (ImGui::MenuItem("Mode d'emploi (page web)")) {
            SDL_OpenURL("https://github.com/arey/zegame-reborn/blob/main/editor/README.md");
        }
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
    ImGui::SameLine();
    if (ImGui::Button("Vérifier (F6)")) {
        testing_.reset();
        show(Dialog::Checks);
    }
    ImGui::SetItemTooltip("Cherche ce qui ne marcherait pas dans le jeu");
    area_.x = 0;
    area_.y += ImGui::GetWindowSize().y;
    area_.w = std::max(1.0f, display.x - kPanelWidth);
    area_.h = std::max(1.0f, display.y - area_.y - ImGui::GetFrameHeight() - 8);
    ImGui::End();
}

void EditorWindow::drawPalette() {
    ImGui::SetNextWindowPos(ImVec2(area_.x + area_.w, area_.y));
    ImGui::SetNextWindowSize(ImVec2(kPanelWidth, std::max(1.0f, area_.h - propertiesHeight())));
    ImGui::Begin("Palette", nullptr, kPanel);
    for (const Layer layer : {Layer::Scenery, Layer::Ground, Layer::Characters, Layer::Zones}) {
        if (ImGui::RadioButton(label(layer), layer_ == layer)) {
            chooseLayer(layer);
        }
        ImGui::SetItemTooltip("Les outils ne touchent qu'à ce calque");
        if (layer != Layer::Zones) {
            ImGui::SameLine();
        }
    }
    if (layer_ == Layer::Zones) {
        ImGui::Separator();
        drawZones();
        ImGui::End();
        return;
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

float EditorWindow::propertiesHeight() const {
    const bool detailed = selected_ && layer_ != Layer::Characters;
    return std::min(detailed ? 330.0f : 170.0f, area_.h / 2);
}

void EditorWindow::drawZones() {
    ImGui::TextWrapped("Une zone prévient les décors qui lui sont reliés quand quelqu'un y marche. "
                       "Tirer avec la souris pour la dessiner.");
    ImGui::Spacing();
    for (const auto& [shape, name] : {std::pair(GroundZone::Shape::Rectangle, "Rectangle"),
                                      std::pair(GroundZone::Shape::Circle, "Cercle")}) {
        if (ImGui::RadioButton(name, tool_ == Tool::Place && shape_ == shape)) {
            const auto object = linkTo_; // only its shape changes
            chooseShape(shape);
            choose(Tool::Place);
            linkTo_ = object;
        }
        if (shape == GroundZone::Shape::Rectangle) {
            ImGui::SameLine();
        }
    }
    const std::vector<GroundZone>& zones = document_.map().zones;
    ImGui::SeparatorText("Zones de la carte");
    if (zones.empty()) {
        ImGui::TextDisabled("Aucune pour l'instant");
    }
    if (ImGui::BeginChild("zones")) {
        for (std::size_t i = 0; i < zones.size(); ++i) {
            ImGui::PushID(static_cast<int>(i));
            if (ImGui::Selectable(nameOf(zones[i]).c_str(), selected_ == i)) {
                go(Layer::Zones, i);
            }
            ImGui::PopID();
        }
    }
    ImGui::EndChild();
}

void EditorWindow::drawProperties() {
    const float height = propertiesHeight();
    ImGui::SetNextWindowPos(ImVec2(area_.x + area_.w, area_.y + area_.h - height));
    ImGui::SetNextWindowSize(ImVec2(kPanelWidth, height));
    ImGui::Begin("Propriétés", nullptr, kPanel);
    if (!selected_) {
        drawMapSummary();
    } else if (layer_ == Layer::Zones) {
        drawZone();
    } else if (layer_ == Layer::Characters) {
        const Square square = squareOf(*selected_);
        ImGui::Text("%s, case %d, %d", tileOf(*selected_)->name.c_str(), square.u, square.v);
        if (ImGui::Button("Supprimer")) {
            removeSelection();
        }
    } else {
        drawObject();
    }
    ImGui::End();
}

void EditorWindow::drawMapSummary() {
    const MapFile& map = document_.map();
    ImGui::Text("Carte %s", map.name.str().c_str());
    ImGui::Text("%d x %d cases", map.width, map.height);
    ImGui::Text("%zu objets, %zu zone%s", map.objects.size(), map.zones.size(),
                map.zones.size() > 1 ? "s" : "");
    ImGui::Text("%zu personnage%s", map.characters.size(), map.characters.size() > 1 ? "s" : "");
    if (!document_.hero()) {
        ImGui::TextWrapped("Le départ du héros n'est pas choisi.");
    }
}

void EditorWindow::drawObject() {
    const std::size_t index = *selected_;
    const MapObject object = document_.map().objects[index];
    const Tile* tile = catalog_.find(object.tile);
    const std::string name = tile != nullptr ? tile->name : "?";
    ImGui::Text("%s, case %d, %d", name.c_str(), object.u, object.v);
    if (object.fixedId()) {
        ImGui::TextDisabled("Identifiant %d", object.id);
    }
    const Script* script = findScript(object.script);
    const std::string unknown = "Script " + std::to_string(object.script);
    const char* current = object.script == 0  ? "Aucune"
                          : script != nullptr ? script->title
                                              : unknown.c_str();
    ImGui::SeparatorText("Action");
    ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##action", current)) {
        if (ImGui::Selectable("Aucune", object.script == 0)) {
            document_.setScript(index, 0);
        }
        for (const Script& one : scripts()) {
            if (suits(one, name)) {
                if (ImGui::Selectable(one.title, object.script == one.id)) {
                    document_.setScript(index, one.id);
                }
                ImGui::SetItemTooltip("%s", one.help);
            }
        }
        ImGui::EndCombo();
    }
    if (script != nullptr) {
        ImGui::TextWrapped("%s", script->help);
    }
    const std::vector<std::size_t> zones = document_.zonesOf(index);
    std::optional<std::size_t> shown;
    for (const std::size_t zone : zones) {
        ImGui::PushID(static_cast<int>(zone));
        if (ImGui::Button(nameOf(document_.map().zones[zone]).c_str())) {
            shown = zone;
        }
        ImGui::SetItemTooltip("Montrer la zone");
        ImGui::PopID();
    }
    const bool draws = script != nullptr && script->zone == NeedsZone::Yes && zones.empty() &&
                       ImGui::Button("Dessiner sa zone");
    if (ImGui::Button("Supprimer")) {
        removeSelection();
    } else if (draws) {
        drawZoneFor(index);
    } else if (shown) {
        go(Layer::Zones, *shown);
    }
}

void EditorWindow::drawZone() {
    const std::size_t index = *selected_;
    GroundZone zone = document_.map().zones[index];
    if (namedZone_ != index || !ImGui::IsAnyItemActive()) {
        const std::string name = nameOf(zone);
        zoneName_.fill('\0');
        std::copy_n(name.begin(), std::min(name.size(), zoneName_.size() - 1), zoneName_.begin());
        namedZone_ = index;
    }
    ImGui::SetNextItemWidth(200);
    ImGui::InputText("Nom", zoneName_.data(), zoneName_.size(),
                     ImGuiInputTextFlags_CallbackCharFilter, onlyLatin);
    if (ImGui::IsItemDeactivatedAfterEdit() && zoneName_.front() != '\0') {
        zone.name.set(latinToCp1252(zoneName_.data()));
        document_.changeZone(index, zone);
    }
    if (zone.shape == GroundZone::Shape::Circle) {
        ImGui::Text("Cercle, rayon de %.1f cases", zone.geometry[2] / kSquareSide);
    } else {
        ImGui::Text("Rectangle, %.0f x %.0f cases", std::abs(zone.geometry[2]) / kSquareSide,
                    std::abs(zone.geometry[3]) / kSquareSide);
    }
    ImGui::SeparatorText("Décors reliés");
    std::optional<std::size_t> shown;
    std::optional<int> removed;
    for (const int id : zone.objects) {
        ImGui::PushID(id);
        const auto object = document_.objectWithId(id);
        std::string name = "Objet absent";
        if (object) {
            const Tile* tile = catalog_.find(document_.map().objects[*object].tile);
            const Script* script = findScript(document_.map().objects[*object].script);
            name = (tile != nullptr ? tile->name : "?") + std::string(" : ") +
                   (script != nullptr ? script->title : "sans action");
        }
        if (ImGui::SmallButton("x")) {
            removed = id;
        }
        ImGui::SetItemTooltip("Ne plus relier");
        ImGui::SameLine();
        if (ImGui::Selectable(name.c_str()) && object) {
            shown = object;
        }
        ImGui::PopID();
    }
    if (linking_) {
        ImGui::TextWrapped("Cliquez sur le décor à relier, sur la carte.");
        if (ImGui::Button("Abandonner")) {
            linking_ = false;
        }
    } else if (ImGui::Button("Relier un décor")) {
        choose(Tool::Select);
        linking_ = true;
    }
    if (ImGui::Button("Supprimer la zone")) {
        removeSelection();
    } else if (removed) {
        document_.unlink(index, *removed);
    } else if (shown) {
        go(document_.map().objects[*shown].layer, *shown);
    }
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
    spot_ = square;
    mouse_ = {static_cast<int>(std::floor(square.x)), static_cast<int>(std::floor(square.y))};
    mouseOnMap_ = (hovered || pressed_) && document_.inside(mouse_.u, mouse_.v);

    const bool clicked = hovered && !pressed_ && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
    if (layer_ == Layer::Zones) {
        useZones(clicked);
        return;
    }
    if (clicked) {
        message_.clear();
        pressed_ = last_ = mouse_;
        document_.beginStroke();
        if (tool_ == Tool::Select) {
            selected_ = itemUnderMouse(layer_);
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

void EditorWindow::useZones(bool clicked) {
    if (clicked) {
        message_.clear();
        if (linking_) {
            linkUnderMouse();
            return;
        }
        if (tool_ == Tool::Erase) {
            if (const auto zone = document_.zoneAt(spot_.x, spot_.y)) {
                removeItem(*zone);
            }
            return;
        }
        if (tool_ == Tool::Place && !mouseOnMap_) {
            return;
        }
        pressed_ = mouse_;
        handle_.reset();
        if (tool_ == Tool::Select) {
            if (selected_) {
                const auto corners = handles(document_.map().zones[*selected_]);
                const ImVec2 at = ImGui::GetIO().MousePos;
                for (std::size_t i = 0; i < corners.size(); ++i) {
                    const ImVec2 corner = screenPoint(corners[i].x, corners[i].y);
                    if (std::abs(at.x - corner.x) <= kHandle + 2 &&
                        std::abs(at.y - corner.y) <= kHandle + 2) {
                        handle_ = i;
                    }
                }
            }
            if (!handle_) {
                selected_ = document_.zoneAt(spot_.x, spot_.y);
            }
        }
    }
    if (!pressed_ || ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        return;
    }
    if (const auto zone = draft()) {
        if (!document_.inside(static_cast<int>(std::floor(zone->centreU())),
                              static_cast<int>(std::floor(zone->centreV())))) {
            tell("La zone serait hors de la carte.");
        } else if (tool_ == Tool::Place) {
            const auto object = std::exchange(linkTo_, std::nullopt);
            document_.beginStroke();
            const std::size_t added = document_.addZone(*zone);
            if (object) {
                document_.link(added, *object);
            }
            document_.endStroke();
            choose(Tool::Select);
            selected_ = added;
            tell(object ? "Zone reliée au décor."
                        : "Zone ajoutée : reliez-lui un décor, qui réagira.");
        } else {
            document_.changeZone(*selected_, *zone);
        }
    }
    handle_.reset();
    pressed_.reset();
}

std::vector<Point> EditorWindow::handles(const GroundZone& zone) const {
    const double left = zone.geometry[0] / kSquareSide;
    const double top = zone.geometry[1] / kSquareSide;
    const double width = zone.geometry[2] / kSquareSide; // or the radius
    if (zone.shape == GroundZone::Shape::Circle) {
        return {{left + width, top}};
    }
    const double height = zone.geometry[3] / kSquareSide;
    return {{left, top}, {left + width, top}, {left + width, top + height}, {left, top + height}};
}

std::optional<GroundZone> EditorWindow::draft() const {
    if (layer_ != Layer::Zones || !pressed_) {
        return std::nullopt;
    }
    const auto square = [&](Square at) { // on the map
        return Square{std::clamp(at.u, 0, document_.map().width - 1),
                      std::clamp(at.v, 0, document_.map().height - 1)};
    };
    if (tool_ == Tool::Place) {
        const Square from = *pressed_;
        const Square to = square(mouse_);
        if (shape_ == GroundZone::Shape::Circle) {
            // Up to the middle of the square under the mouse, and a little more.
            const double radius = std::hypot(to.u - from.u, to.v - from.v) + 0.5;
            return zoneBetween(shape_, {from.u + 0.5, from.v + 0.5},
                               {from.u + 0.5 + radius, from.v + 0.5});
        }
        return zoneBetween(shape_,
                           {static_cast<double>(std::min(from.u, to.u)),
                            static_cast<double>(std::min(from.v, to.v))},
                           {std::max(from.u, to.u) + 1.0, std::max(from.v, to.v) + 1.0});
    }
    if (tool_ != Tool::Select || !selected_) {
        return std::nullopt;
    }
    GroundZone zone = document_.map().zones[*selected_];
    if (!handle_) {
        zone.geometry[0] += (mouse_.u - pressed_->u) * kSquareSide;
        zone.geometry[1] += (mouse_.v - pressed_->v) * kSquareSide;
        return *pressed_ == mouse_ ? std::nullopt : std::optional(zone);
    }
    if (zone.shape == GroundZone::Shape::Circle) {
        zone.geometry = zoneBetween(zone.shape, {zone.centreU(), zone.centreV()}, spot_).geometry;
        return zone;
    }
    const Point fixed = handles(zone)[(*handle_ + 2) % 4];
    const Point moved = handles(zone)[*handle_];
    // At least one square, on the same side.
    const auto along = [](double from, double old, double now) {
        const double wanted = std::round(now);
        return old >= from ? std::max(wanted, from + 1) : std::min(wanted, from - 1);
    };
    zone.geometry =
        zoneBetween(zone.shape, fixed,
                    {along(fixed.x, moved.x,
                           std::clamp(spot_.x, 0.0, static_cast<double>(document_.map().width))),
                     along(fixed.y, moved.y,
                           std::clamp(spot_.y, 0.0, static_cast<double>(document_.map().height)))})
            .geometry;
    return zone;
}

void EditorWindow::drawZoneFor(std::size_t object) {
    chooseLayer(Layer::Zones);
    choose(Tool::Place);
    linkTo_ = object;
    tell("Tirez avec la souris sur la carte pour dessiner la zone.");
}

void EditorWindow::linkUnderMouse() {
    const auto object = itemUnderMouse(Layer::Scenery);
    if (!object || !selected_) {
        tell("Pas de décor ici. Échap pour abandonner.");
        return;
    }
    linking_ = false;
    if (!document_.link(*selected_, *object)) {
        tell("Ce décor est déjà relié à la zone.");
        return;
    }
    tell(document_.map().objects[*object].script != 0
             ? "Décor relié."
             : "Décor relié : cliquez sur son nom pour choisir son action.");
}

void EditorWindow::go(Layer layer, std::size_t item) {
    chooseLayer(layer);
    choose(Tool::Select);
    selected_ = item;
    if (layer == Layer::Zones) {
        const GroundZone& zone = document_.map().zones[item];
        look(zone.centreU(), zone.centreV(), zoom_);
    } else {
        const Square square = squareOf(item);
        look(square.u + 0.5, square.v + 0.5, zoom_);
    }
}

const std::vector<Problem>& EditorWindow::problems() {
    if (problemsRevision_ != document_.revision()) {
        problems_ = checkMap(document_, catalog_);
        problemsRevision_ = document_.revision();
    }
    return problems_;
}

void EditorWindow::apply(Square square, bool dragging) {
    if (tool_ == Tool::Place) {
        placeAt(square, dragging);
        return;
    }
    std::optional<std::size_t> item;
    if (!dragging) {
        item = itemUnderMouse(layer_);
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
    if (layer_ == Layer::Zones) {
        document_.removeZone(item);
    } else if (layer_ == Layer::Characters) {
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

std::optional<std::size_t> EditorWindow::itemUnderMouse(Layer layer) const {
    if (layer == Layer::Ground) {
        return document_.objectAt(layer, mouse_.u, mouse_.v);
    }
    // What is seen, not the square: the top of a tree is far above it.
    const ImVec2 at = ImGui::GetIO().MousePos;
    const Point point = mapPoint({at.x, at.y});
    const int x = static_cast<int>(std::floor(point.x));
    const int y = static_cast<int>(std::floor(point.y));
    for (auto sprite = scene_.scenery.rbegin(); sprite != scene_.scenery.rend(); ++sprite) {
        const int item = layer == Layer::Characters ? sprite->character : sprite->object;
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
    return layer == Layer::Characters ? document_.characterAt(mouse_.u, mouse_.v) : std::nullopt;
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

    if (showZones_ || layer_ == Layer::Zones) {
        drawZoneShapes();
    }
    if (layer_ == Layer::Characters) { // even behind a house
        for (const MapCharacter& character : map.characters) {
            diamond(character.u, character.v,
                    character.kind == CharacterKind::Hero ? IM_COL32(80, 220, 80, 255)
                                                          : IM_COL32(120, 180, 255, 255),
                    false);
        }
    }
    if (selected_ && layer_ != Layer::Zones) {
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

void EditorWindow::drawShape(const GroundZone& zone, unsigned line, unsigned inside,
                             float thickness) {
    std::vector<ImVec2> points;
    if (zone.shape == GroundZone::Shape::Circle) {
        constexpr int kPoints = 48;
        for (int i = 0; i < kPoints; ++i) {
            const double angle = 2 * std::numbers::pi * i / kPoints;
            const double radius = zone.geometry[2] / kSquareSide;
            points.push_back(screenPoint(zone.centreU() + radius * std::cos(angle),
                                         zone.centreV() + radius * std::sin(angle)));
        }
    } else {
        for (const Point& corner : handles(zone)) {
            points.push_back(screenPoint(corner.x, corner.y));
        }
    }
    ImDrawList* list = ImGui::GetWindowDrawList();
    list->AddConvexPolyFilled(points.data(), static_cast<int>(points.size()), inside);
    list->AddPolyline(points.data(), static_cast<int>(points.size()), line, thickness,
                      ImDrawFlags_Closed);
}

void EditorWindow::drawZoneShapes() {
    ImDrawList* list = ImGui::GetWindowDrawList();
    const MapFile& map = document_.map();
    const bool active = layer_ == Layer::Zones;
    constexpr ImU32 kChosen = IM_COL32(255, 230, 0, 255);
    const auto shown = draft();
    std::vector<std::size_t> highlighted; // those of the selected object
    if (selected_ && (layer_ == Layer::Scenery || layer_ == Layer::Ground)) {
        highlighted = document_.zonesOf(*selected_);
    }
    for (std::size_t i = 0; i < map.zones.size(); ++i) {
        const bool chosen = active && selected_ == i;
        const GroundZone& zone = chosen && shown ? *shown : map.zones[i];
        const bool bright = chosen || std::ranges::count(highlighted, i) > 0;
        drawShape(zone, bright ? kChosen : IM_COL32(200, 130, 255, active ? 255 : 150),
                  IM_COL32(170, 90, 255, active ? 60 : 25), bright ? 3.0f : 2.0f);
        const ImVec2 centre = screenPoint(zone.centreU(), zone.centreV());
        if (bright) { // what it triggers
            for (const int id : zone.objects) {
                if (const auto object = document_.objectWithId(id)) {
                    const ImVec2 to =
                        screenPoint(map.objects[*object].u + 0.5, map.objects[*object].v + 0.5);
                    list->AddLine(centre, to, kChosen, 2);
                    list->AddCircleFilled(to, 5, kChosen);
                }
            }
        }
        if (active || bright) {
            const std::string name = nameOf(zone);
            const ImVec2 size = ImGui::CalcTextSize(name.c_str());
            const ImVec2 at(centre.x - size.x / 2, centre.y - size.y / 2);
            list->AddRectFilled(ImVec2(at.x - 4, at.y - 2),
                                ImVec2(at.x + size.x + 4, at.y + size.y + 2),
                                IM_COL32(20, 10, 30, 190), 4);
            list->AddText(at, IM_COL32_WHITE, name.c_str());
        }
        if (chosen && tool_ == Tool::Select) {
            for (const Point& corner : handles(zone)) {
                const ImVec2 at = screenPoint(corner.x, corner.y);
                list->AddRectFilled(ImVec2(at.x - kHandle, at.y - kHandle),
                                    ImVec2(at.x + kHandle, at.y + kHandle), IM_COL32_WHITE);
                list->AddRect(ImVec2(at.x - kHandle, at.y - kHandle),
                              ImVec2(at.x + kHandle, at.y + kHandle), IM_COL32_BLACK);
            }
        }
    }
    if (shown && tool_ == Tool::Place) {
        drawShape(*shown, kChosen, IM_COL32(170, 90, 255, 90), 3);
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
    case Dialog::Checks:
        drawChecks();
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
                               "Maj + F5 : la tester, le héros au milieu de l'écran\n"
                               "F6 : chercher ce qui ne marcherait pas\n\n"
                               "Zones : tirer pour en dessiner une, puis lui relier un décor.\n"
                               "Un décor sélectionné montre les actions qu'il peut avoir.\n\n"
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
#ifdef __EMSCRIPTEN__
    if (ImGui::Button("Importer...")) {
        chooseFiles();
    }
    ImGui::SameLine();
#endif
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

void EditorWindow::drawChecks() {
    const std::vector<Problem>& found = problems();
    ImGui::SeparatorText("Vérification de la carte");
    if (found.empty()) {
        ImGui::TextUnformatted("Rien à signaler.");
    } else {
        ImGui::TextDisabled("Cliquer sur une ligne montre l'endroit.");
        const float height = ImGui::GetTextLineHeightWithSpacing() *
                             static_cast<float>(std::min<std::size_t>(2 * found.size() + 1, 16));
        std::optional<std::size_t> chosen;
        if (ImGui::BeginChild("remarques", ImVec2(620, height))) {
            for (std::size_t i = 0; i < found.size(); ++i) {
                ImGui::PushID(static_cast<int>(i));
                const std::string text =
                    (found[i].serious ? "À corriger. " : "À savoir. ") + found[i].text;
                const float width = ImGui::GetContentRegionAvail().x;
                const ImVec2 from = ImGui::GetCursorScreenPos();
                const ImVec2 size = ImGui::CalcTextSize(text.c_str(), nullptr, false, width);
                if (ImGui::Selectable("##remarque", false,
                                      ImGuiSelectableFlags_NoAutoClosePopups |
                                          (found[i].layer ? 0 : ImGuiSelectableFlags_Disabled),
                                      ImVec2(width, size.y))) {
                    chosen = i;
                }
                ImGui::GetWindowDrawList()->AddText(ImGui::GetFont(), ImGui::GetFontSize(), from,
                                                    found[i].serious ? IM_COL32(255, 150, 120, 255)
                                                                     : IM_COL32(230, 230, 230, 255),
                                                    text.c_str(), nullptr, width);
                ImGui::PopID();
            }
        }
        ImGui::EndChild();
        if (chosen) {
            go(*found[*chosen].layer, found[*chosen].item);
            dialog_ = Dialog::None;
        }
    }
    if (testing_) {
        if (ImGui::Button("Tester quand même")) {
            dialog_ = Dialog::None;
            startTest(*testing_);
        }
        ImGui::SameLine();
    }
    if (ImGui::Button("Fermer")) {
        dialog_ = Dialog::None;
    }
}

void EditorWindow::shortcuts() {
    const char zoomKey = std::exchange(zoomKey_, '\0');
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
    } else if (pressed(ImGuiKey_F6)) {
        testing_.reset();
        show(Dialog::Checks);
    } else if (linking_ && pressed(ImGuiKey_Escape)) {
        linking_ = false;
        message_.clear();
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
    const SDL_FPoint middle{area_.x + area_.w / 2, area_.y + area_.h / 2};
    switch (zoomKey) {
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
    linkTo_.reset();
    linking_ = false;
}

void EditorWindow::chooseLayer(Layer layer) {
    layer_ = layer;
    selected_.reset();
    linkTo_.reset();
    linking_ = false;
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
    chooseLayer(layer_);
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
#ifdef __EMSCRIPTEN__
    storeMaps();
    tell("Carte enregistrée dans ce navigateur.");
#else
    tell("Carte enregistrée.");
#endif
    return true;
}

void EditorWindow::importFrom(const fs::path& folder) {
    const ImportedMaps maps = importMaps(catalog_, folder, playerLevelsFolder());
    listMaps();
    if (maps.names.size() == 1 && !document_.modified() &&
        (dialog_ == Dialog::None || dialog_ == Dialog::Open)) {
        open(playerLevelsFolder() / (maps.names.front() + ".niv"));
    }
    std::string message;
    for (const std::string& name : maps.names) {
        message += (message.empty() ? "Importé : " : ", ") + name;
    }
    for (const std::string& file : maps.refused) {
        message += (message.empty() ? "" : ". ") + file;
    }
    tell(message.empty() ? "Aucune carte dans ces fichiers." : message);
#ifdef __EMSCRIPTEN__
    if (!maps.names.empty()) {
        storeMaps();
    }
#endif
}

#ifdef __EMSCRIPTEN__
void EditorWindow::download() {
    if (path_.empty()) { // the map needs a name
        afterSaving_ = [this] { download(); };
        show(Dialog::SaveAs);
        return;
    }
    const fs::path folder = "/download";
    const std::string name = utf8(path_.stem());
    std::string error;
    if (exportMap(document_, name, folder, error)) {
        downloadFolder(folder.string(), name);
        tell("Carte téléchargée : " + name + ".zip");
    } else {
        tell(error);
    }
}
#endif

void EditorWindow::removeSelection() {
    if (selected_) {
        removeItem(*selected_);
        selected_.reset();
        linking_ = false;
    }
}

void EditorWindow::undo() {
    document_.undo();
    chooseLayer(layer_);
}

void EditorWindow::redo() {
    document_.redo();
    chooseLayer(layer_);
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
    if (!problems().empty() && problems().front().serious) {
        testing_ = here;
        show(Dialog::Checks);
        return;
    }
    startTest(here);
}

void EditorWindow::startTest(bool here) {
    std::vector<std::string> arguments;
    if (!prepareTest(arguments, here)) {
        return;
    }
#ifdef __EMSCRIPTEN__
    openGame(arguments);
    tell("Le jeu s'ouvre dans un autre onglet.");
#else
    game_ = startProgram(Program::Game, arguments);
    tell(game_ != nullptr ? "Le jeu démarre dans une autre fenêtre."
                          : std::string("Le jeu ne démarre pas : ") + SDL_GetError());
#endif
}

} // namespace zg::editor
