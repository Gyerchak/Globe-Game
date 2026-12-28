#include <png.h>
#include <tiffio.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <vector>

namespace fs = std::filesystem;
using Byte = std::uint8_t;
constexpr int size = 32768, width = 8192, height = 4096;
constexpr int dx = size / width, dy = size / height, area = dx * dy;
struct Pixel {
    Byte mean, depth, land, peak;
};
static_assert(sizeof(Pixel) == 4);
using Atlas = std::vector<Pixel>;

auto openFile(const fs::path& path, const char* mode) {
    auto closeFile = [](FILE* handle) { fclose(handle); };
    std::unique_ptr<FILE, decltype(closeFile)> f(fopen(path.c_str(), mode), closeFile);
    if (!f)
        throw std::runtime_error("Cannot open " + path.string());
    return f;
}

// Keep libpng error jumps local to calls with no live temporary resources.
struct Reader {
    png_structp png = png_create_read_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
    png_infop info = png ? png_create_info_struct(png) : nullptr;
    ~Reader() {
        if (png)
            png_destroy_read_struct(&png, &info, nullptr);
    }

    void start(FILE* file) {
        if (!info || setjmp(png_jmpbuf(png)))
            throw std::runtime_error("PNG header error");
        png_init_io(png, file);
        png_set_user_limits(png, size, size);
        png_read_info(png, info);
        if (png_get_image_width(png, info) != size || png_get_image_height(png, info) != size ||
            png_get_color_type(png, info) != PNG_COLOR_TYPE_GRAY || png_get_bit_depth(png, info) != 8 ||
            png_get_interlace_type(png, info) != PNG_INTERLACE_NONE)
            throw std::runtime_error("Expected 32768-square non-interlaced gray8 PNG");
    }
    void read(Byte* row) {
        if (setjmp(png_jmpbuf(png)))
            throw std::runtime_error("PNG decoding error");
        if (row)
            png_read_row(png, row, nullptr);
        else
            png_read_end(png, nullptr);
    }
};

void reduce(const fs::path& src, const fs::path& dest, Atlas& atlas) {
    std::unique_ptr<TIFF, decltype(&TIFFClose)> tif(TIFFOpen((src / "squarecolormap.tif").c_str(), "r"),
                                                    TIFFClose);
    auto field = [&]<class T>(uint32_t tag, T expected) {
        T value{};
        return TIFFGetFieldDefaulted(tif.get(), tag, &value) && value == expected;
    };
    if (!tif || !field(TIFFTAG_IMAGEWIDTH, uint32_t(size)) || !field(TIFFTAG_IMAGELENGTH, uint32_t(size)) ||
        TIFFIsTiled(tif.get()) || !field(TIFFTAG_BITSPERSAMPLE, uint16_t(8)) ||
        !field(TIFFTAG_SAMPLESPERPIXEL, uint16_t(3)) ||
        !field(TIFFTAG_PHOTOMETRIC, uint16_t(PHOTOMETRIC_RGB)) ||
        !field(TIFFTAG_PLANARCONFIG, uint16_t(PLANARCONFIG_CONTIG)) ||
        !field(TIFFTAG_ORIENTATION, uint16_t(ORIENTATION_TOPLEFT)))
        throw std::runtime_error("Expected 32768-square top-left striped, contiguous RGB8 TIFF");

    auto file = openFile(src / "heightmap.png", "rb");
    Reader reader;
    reader.start(file.get());
    auto detail = openFile(dest / "detail.bin", "wb");
    std::vector<Byte> row(size), rgb(size * 3);
    for (int y = 0; y < height; ++y) {
        std::array<int, width> sums{}, counts{};
        Pixel* out = atlas.data() + y * width;
        for (int j = 0; j < dy; ++j) {
            reader.read(row.data());
            if (TIFFReadScanline(tif.get(), rgb.data(), y * dy + j) < 0)
                throw std::runtime_error("TIFF decoding failed at row " + std::to_string(y * dy + j));
            for (int i = 0; i < size; ++i) {
                const Byte* c = rgb.data() + 3 * i;
                bool land = c[2] <= std::max(c[0], c[1]);
                row[i] = land ? std::max<Byte>(1, row[i]) : 0;
                int x = i / dx;
                sums[x] += row[i];
                counts[x] += land;
                out[x].peak = std::max(out[x].peak, row[i]);
            }
            if (fwrite(row.data(), 1, size, detail.get()) != size)
                throw std::runtime_error("detail.bin write failed");
        }
        for (int x = 0; x < width; ++x) {
            out[x].mean = (sums[x] + area / 2) / area;
            out[x].land = (counts[x] * 255 + area / 2) / area;
        }
    }
    reader.read(nullptr);
    if (fclose(detail.release()))
        throw std::runtime_error("detail.bin close failed");
}

// Two chamfer sweeps. Pad with wrapped longitude up to the saturation radius.
void depth(Atlas& atlas) {
    constexpr int radius = 160, stride = width + 2 * radius + 2;
    constexpr int step = 10, diagonal = 14, cap = radius * step;
    std::vector<uint16_t> d(stride * (height + 2), cap);
    for (int y = 0; y < height; ++y) {
        auto* p = d.data() + stride * (y + 1) + 1;
        for (int x = -radius; x < width + radius; ++x, ++p)
            *p = atlas[y * width + (x + width) % width].land
                     ? 0
                     : std::min({cap, p[-1] + step, p[-stride] + step, p[-stride - 1] + diagonal,
                                 p[-stride + 1] + diagonal});
    }
    for (int y = height - 1; y >= 0; --y) {
        auto* row = d.data() + stride * (y + 1) + 1 + radius;
        for (int x = width + radius - 1; x >= -radius; --x) {
            auto* p = row + x;
            *p = std::min(
                {int(*p), p[1] + step, p[stride] + step, p[stride - 1] + diagonal, p[stride + 1] + diagonal});
        }
        for (int x = 0; x < width; ++x)
            atlas[y * width + x].depth = (row[x] * 255 + cap / 2) / cap;
    }
}

struct Writer {
    png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
    png_infop info = png ? png_create_info_struct(png) : nullptr;
    ~Writer() {
        if (png)
            png_destroy_write_struct(&png, &info);
    }
    void save(FILE* file, const Atlas& atlas) {
        if (!info || setjmp(png_jmpbuf(png)))
            throw std::runtime_error("PNG encoding failed");
        png_init_io(png, file);
        png_set_IHDR(png, info, width, height, 8, PNG_COLOR_TYPE_RGBA, PNG_INTERLACE_NONE,
                     PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
        png_set_compression_level(png, 3);
        png_write_info(png, info);
        for (int y = 0; y < height; ++y)
            png_write_row(png, reinterpret_cast<const Byte*>(atlas.data() + y * width));
        png_write_end(png, info);
    }
};

int main(int argc, char** argv) try {
    if (argc != 3)
        throw std::runtime_error("Usage: bake INPUT_DIR OUTPUT_DIR");
    fs::path dest(argv[2]);
    fs::create_directories(dest);
    Atlas atlas(width * height);
    reduce(argv[1], dest, atlas);
    depth(atlas);
    auto file = openFile(dest / "atlas.png", "wb");
    Writer{}.save(file.get(), atlas);
    if (fclose(file.release()))
        throw std::runtime_error("atlas.png close failed");
} catch (const std::exception& e) {
    fprintf(stderr, "bake: %s\n", e.what());
    return 1;
}
