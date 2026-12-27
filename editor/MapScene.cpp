// SPDX-License-Identifier: GPL-3.0-or-later
#include "MapScene.h"

#include "ZeNain.h" // first: the other engine headers need it

#include "Consts.h"

#include <algorithm>
#include <map>

namespace zg::editor {

Point toPixels(double u, double v) {
    return {(u - v) * ISO_WIDTH_HALF, (u + v) * ISO_HEIGHT_HALF};
}

Point toSquares(double x, double y) {
    const double across = x / ISO_WIDTH_HALF;
    const double down = y / ISO_HEIGHT_HALF;
    return {(down + across) / 2, (down - across) / 2};
}

Sprite spriteOf(const Tile& tile, int u, int v) {
    Sprite sprite;
    sprite.tile = &tile;
    sprite.x = (u - v) * ISO_WIDTH_HALF - tile.originX;
    sprite.y = (u + v) * ISO_HEIGHT_HALF - tile.originY;
    sprite.width = tile.width;
    sprite.height = tile.height;
    return sprite;
}

Scene buildScene(const MapDocument& document, const TileCatalog& catalog) {
    const MapFile& map = document.map();
    Scene scene;
    std::vector<bool> drawn(map.objects.size());
    std::multimap<int, Sprite> byHeight; // keeps the order of the squares at the same height

    // From the back to the front, row by row, and from the left to the right.
    for (int row = 0; row <= map.width + map.height - 2; ++row) {
        const int last = std::min(row, map.width - 1);
        for (int u = std::max(0, row - map.height + 1); u <= last; ++u) {
            const int v = row - u;
            if (const auto index = document.objectAt(Layer::Ground, u, v);
                index && !drawn[*index]) {
                drawn[*index] = true;
                const MapObject& object = map.objects[*index];
                Sprite sprite = spriteOf(*catalog.find(object.tile), object.u, object.v);
                sprite.object = static_cast<int>(*index);
                scene.ground.push_back(sprite);
            }
            if (!document.isMain(Layer::Scenery, u, v)) {
                continue;
            }
            const std::size_t index = *document.objectAt(Layer::Scenery, u, v);
            const Tile& tile = *catalog.find(map.objects[index].tile);
            Sprite sprite = spriteOf(tile, u, v);
            sprite.object = static_cast<int>(index);
            if (tile.whole) {
                byHeight.emplace(row * ISO_HEIGHT_HALF, sprite);
                continue;
            }
            for (const Tile::Square& square : tile.squares) {
                if (!square.slice) {
                    continue;
                }
                Sprite slice = sprite;
                slice.left = std::clamp(square.left, 0, tile.width);
                slice.top = std::clamp(square.top, 0, tile.height);
                slice.width = std::clamp(square.right, slice.left, tile.width) - slice.left;
                slice.height = std::clamp(square.bottom, slice.top, tile.height) - slice.top;
                slice.x += slice.left;
                slice.y += slice.top;
                const int below = (row + square.u + square.v) * ISO_HEIGHT_HALF;
                byHeight.emplace(below + ISO_HEIGHT_HALF * 3 / 4, slice);
            }
        }
    }
    for (std::size_t i = 0; i < map.characters.size(); ++i) {
        const MapCharacter& character = map.characters[i];
        Sprite sprite = spriteOf(catalog.character(character.kind), character.u, character.v);
        sprite.character = static_cast<int>(i);
        byHeight.emplace((character.u + character.v + 1) * ISO_HEIGHT_HALF, sprite);
    }
    scene.scenery.reserve(byHeight.size());
    for (const auto& [height, sprite] : byHeight) {
        scene.scenery.push_back(sprite);
    }
    return scene;
}

} // namespace zg::editor
