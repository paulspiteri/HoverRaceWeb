#pragma once

#include <cstdint>
#include <fstream>
#include <map>
#include <memory>

// Optional overrides. Only the directory is resident between texture uploads.
class HDTextures {
public:
    enum class Kind : uint32_t { Bitmap = 1, Sprite = 2, Background = 3 };
    struct Image {
        int width = 0, height = 0;
        std::unique_ptr<uint32_t[]> pixels;
    };

    explicit HDTextures(const char* path);
    Image load(Kind kind, uint32_t id, int width, int height, uint8_t alpha = 255);

private:
    struct Entry { uint32_t offset, size, crc; };
    std::ifstream file;
    std::map<std::pair<Kind, uint32_t>, Entry> entries;
};
