// SPDX-License-Identifier: GPL-3.0-or-later
#include "MapFile.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <system_error>
#include <utility>

namespace fs = std::filesystem;

namespace zg::editor {
namespace {

constexpr int kMaxItems = 1'000'000; // more than that is a damaged file

// Reads values until one is missing: every later read then fails too.
class Reader {
  public:
    explicit Reader(std::istream& file) : file_(file) {}

    template <class T> T value() {
        T result{};
        ok_ = readLE(file_, result) && ok_;
        return result;
    }
    template <std::size_t N> void text(FixedText<N>& text) {
        ok_ = readBytes(file_, text.bytes.data(), N) && ok_;
    }
    int count() {
        const int result = value<int>();
        ok_ = ok_ && result >= 0 && result <= kMaxItems;
        return ok_ ? result : 0;
    }
    std::vector<int> integers() {
        std::vector<int> values;
        for (int left = count(); left > 0 && ok_; --left) {
            values.push_back(value<int>());
        }
        return values;
    }
    bool ok() const { return ok_; }

  private:
    std::istream& file_;
    bool ok_ = true;
};

MapObject readObject(Reader& reader, float version) {
    MapObject object;
    object.tile = reader.value<int>();
    object.u = reader.value<int>();
    object.v = reader.value<int>();
    object.floor = reader.value<int>();
    object.layer = static_cast<Layer>(reader.value<int>());
    if (version >= 2.1F - 0.0001F) {
        object.id = reader.value<int>();
        object.type = reader.value<int>();
        object.style = reader.value<int>();
        object.states = reader.integers();
        object.memory = reader.integers();
    }
    if (version >= 2.2F - 0.0001F) {
        object.script = reader.value<int>();
    }
    return object;
}

GroundZone readZone(Reader& reader) {
    GroundZone zone;
    zone.shape = static_cast<GroundZone::Shape>(reader.value<int>());
    zone.id = reader.value<int>();
    reader.text(zone.name);
    zone.objects = reader.integers();
    const std::size_t values = zone.shape == GroundZone::Shape::Rectangle ? 4 : 3;
    for (std::size_t i = 0; i < values; ++i) {
        zone.geometry[i] = reader.value<double>();
    }
    return zone;
}

void write(BinaryWriter& writer, const std::vector<int>& values) {
    writer.value(static_cast<int>(values.size()));
    for (const int value : values) {
        writer.value(value);
    }
}

} // namespace

bool GroundZone::contains(double u, double v) const {
    const double x = u * kSquareSide;
    const double y = v * kSquareSide;
    if (shape == Shape::Circle) {
        return std::hypot(x - geometry[0], y - geometry[1]) < geometry[2];
    }
    const auto [left, right] = std::minmax({geometry[0], geometry[0] + geometry[2]});
    const auto [top, bottom] = std::minmax({geometry[1], geometry[1] + geometry[3]});
    return x >= left && x <= right && y >= top && y <= bottom;
}

double GroundZone::centreU() const {
    return (geometry[0] + (shape == Shape::Rectangle ? geometry[2] / 2 : 0)) / kSquareSide;
}

double GroundZone::centreV() const {
    return (geometry[1] + (shape == Shape::Rectangle ? geometry[3] / 2 : 0)) / kSquareSide;
}

bool writeFile(const fs::path& path, std::string_view data) {
    fs::path temporary = path;
    temporary += ".new";
    std::error_code error;
    {
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
        file.write(data.data(), static_cast<std::streamsize>(data.size()));
        if (!file.flush()) {
            file.close();
            fs::remove(temporary, error);
            return false;
        }
    }
    fs::rename(temporary, path, error);
    if (error) {
        std::error_code ignored;
        fs::remove(temporary, ignored);
        return false;
    }
    return true;
}

bool readMap(const fs::path& path, MapFile& map, std::string& error) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        error = "Le fichier ne s'ouvre pas.";
        return false;
    }
    Reader reader(file);
    const float version = reader.value<float>();
    if (!reader.ok() || !(version >= 1.0F && version <= kMapVersion)) {
        error = "Ce fichier n'est pas une carte de ZeGame, ou sa version est inconnue.";
        return false;
    }

    MapFile read;
    reader.text(read.name);
    read.number = reader.value<int>();
    read.width = reader.value<int>();
    read.height = reader.value<int>();
    reader.text(read.library);
    read.floors = reader.value<int>();
    if (reader.ok() && (read.width < 1 || read.width > kMaxMapSide || read.height < 1 ||
                        read.height > kMaxMapSide)) {
        error = "Les dimensions de la carte sont incorrectes.";
        return false;
    }
    for (int left = reader.count(); left > 0 && reader.ok(); --left) {
        MapObject object = readObject(reader, version);
        if (reader.ok() && (object.floor != 1 ||
                            (object.layer != Layer::Ground && object.layer != Layer::Scenery))) {
            error = "Un objet de la carte est sur un plan inconnu.";
            return false;
        }
        read.objects.push_back(std::move(object));
    }
    if (version >= 2.5F) {
        for (int left = reader.count(); left > 0 && reader.ok(); --left) {
            GroundZone zone = readZone(reader);
            if (reader.ok() && zone.shape != GroundZone::Shape::Rectangle &&
                zone.shape != GroundZone::Shape::Circle) {
                error = "Une zone de la carte est d'un type inconnu.";
                return false;
            }
            read.zones.push_back(std::move(zone));
        }
    }
    if (!reader.ok()) {
        error = "La carte est incomplète ou abîmée.";
        return false;
    }
    map = std::move(read);
    return true;
}

std::string encodeMap(const MapFile& map) {
    BinaryWriter writer;
    writer.value(kMapVersion);
    writer.text(map.name);
    writer.value(map.number);
    writer.value(map.width);
    writer.value(map.height);
    writer.text(map.library);
    writer.value(map.floors);
    writer.value(static_cast<int>(map.objects.size()));
    for (const MapObject& object : map.objects) {
        writer.value(object.tile);
        writer.value(object.u);
        writer.value(object.v);
        writer.value(object.floor);
        writer.value(static_cast<int>(object.layer));
        writer.value(object.id);
        writer.value(object.type);
        writer.value(object.style);
        write(writer, object.states);
        write(writer, object.memory);
        writer.value(object.script);
    }
    writer.value(static_cast<int>(map.zones.size()));
    for (const GroundZone& zone : map.zones) {
        writer.value(static_cast<int>(zone.shape));
        writer.value(zone.id);
        writer.text(zone.name);
        write(writer, zone.objects);
        const std::size_t values = zone.shape == GroundZone::Shape::Rectangle ? 4 : 3;
        for (std::size_t i = 0; i < values; ++i) {
            writer.value(zone.geometry[i]);
        }
    }
    return writer.data();
}

} // namespace zg::editor
