#include "HDTextures.h"
#include <SDL3/SDL.h>
#include <cstring>
#include <vector>

// Compile the PNG and JPEG decoders from the renderer's bundled stb_image.
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#define STBI_MAX_DIMENSIONS 16384
#include "stb_image.h"

HDTextures::HDTextures(const char* path) : file(path, std::ios::binary | std::ios::ate)
{
    if (!file) return;
    const auto length = file.tellg();
    file.seekg(0);
    auto read32 = [this]() {
        uint32_t value = 0;
        file.read(reinterpret_cast<char*>(&value), sizeof(value));
        return SDL_Swap32LE(value);
    };
    char magic[4]{};
    file.read(magic, 4);
    const auto version = read32();
    const auto count = read32();
    if (!file || std::memcmp(magic, "HRHD", 4) || version != 1 || count > 4096 ||
        length < 12 + 20 * count) {
        SDL_Log("Ignoring invalid HD texture directory in %s", path);
        return;
    }
    for (uint32_t i = 0; i < count; ++i) {
        const auto kind = static_cast<Kind>(read32());
        const auto id = read32();
        const Entry entry{read32(), read32(), read32()};
        if (!file || entry.offset < 12 + 20 * count || entry.size == 0 ||
            entry.size > 16 * 1024 * 1024 || uint64_t(entry.offset) + entry.size > uint64_t(length))
            continue;
        entries.emplace(std::make_pair(kind, id), entry);
    }
    SDL_Log("%s: indexed %zu HD textures", path, entries.size());
}

HDTextures::Image HDTextures::load(Kind kind, uint32_t id, int width, int height, uint8_t alpha)
{
    const auto it = entries.find({kind, id});
    if (it == entries.end()) return {};
    const auto& entry = it->second;
    std::vector<unsigned char> encoded(entry.size);
    file.clear();
    file.seekg(entry.offset);
    file.read(reinterpret_cast<char*>(encoded.data()), entry.size);
    int w, h, channels;
    if (!file || SDL_crc32(0, encoded.data(), encoded.size()) != entry.crc ||
        !stbi_info_from_memory(encoded.data(), entry.size, &w, &h, &channels) ||
        w < width || h < height || int64_t(w) * height != int64_t(h) * width ||
        (kind == Kind::Bitmap && (w > 1024 || h > 1024 || (width == height && w % 32))) ||
        (kind == Kind::Sprite && (w > 512 || h > 16384)) ||
        (kind == Kind::Background && w > 4096)) {
        SDL_Log("Ignoring invalid HD texture %u/%u", unsigned(kind), id);
        return {};
    }
    auto* rgba = stbi_load_from_memory(encoded.data(), entry.size, &w, &h, &channels, 4);
    if (!rgba) {
        SDL_Log("Could not decode HD texture %u/%u", unsigned(kind), id);
        return {};
    }
    Image image{w, h, std::make_unique_for_overwrite<uint32_t[]>(w*h)};
    if (alpha != 255) {
        for (int i = 3; i < w*h*4; i += 4)
            rgba[i] = (rgba[i] * alpha + 127) / 255;
    }
    std::memcpy(image.pixels.get(), rgba, w*h*4);
    stbi_image_free(rgba);
    SDL_LogDebug(SDL_LOG_CATEGORY_RENDER, "HD texture %u/%u (%d x %d)", unsigned(kind), id, w, h);
    return image;
}
