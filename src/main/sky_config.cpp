// Sky on the Graphics tab (src/game/sky.cpp draws it): Original, Simple, or
// Custom Image, the player's own picture. PC only.
//
// Choose Sky Image reads the picture (PNG, JPEG, BMP, TGA...) and keeps a
// PNG copy in the app folder's sky folder, with an rt64.json that makes it
// RT64's replacement for the dome's stand-in texture (its hash from
// btga::sky_texture_hash()). That folder is loaded after the mods' texture
// packs (lib-patches/RecompFrontend/0024) while Sky is Custom Image.
//
// The picture is a panorama: left to right once round the horizon, top to
// bottom straight up to straight down (equirectangular, about 2:1, as sky
// panoramas and HDRI skies come). One 3:1 or wider is taken as the sky
// alone, straight up to the horizon: it becomes the top half of a 2:1
// picture, and the bottom half repeats its bottom row.
#if !defined(__ANDROID__)

#include "btga_config.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>
#include <vector>

#include "recompui/config.h"
#include "recompui/recompui.h"
#include "recompui/renderer.h"
#include "util/file.h"

// stb_image's implementation is in RT64; the writer's is static here.
#include "stb/stb_image.h"
#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb/stb_image_write.h"

namespace {
    const std::string sky_id = "sky";
    enum : uint32_t { kOriginal = 0, kSimple = 1, kCustom = 2 };

    // Big enough for a sharp sky, small enough for any graphics card (RT64
    // keeps it uncompressed: 128 MB at the most).
    constexpr int kMaxWidth = 8192;
    constexpr int kMaxHeight = 4096;
    constexpr int kMinWidth = 64;
    constexpr int kMinHeight = 32;
    constexpr uintmax_t kMaxFileBytes = 256u << 20;

    uint32_t mode = kOriginal;
    std::filesystem::path loaded_folder; // the folder handed to the renderer

    std::filesystem::path sky_folder() {
        return recompui::file::get_app_folder_path() / "sky";
    }

    std::filesystem::path image_path() {
        return sky_folder() / "sky.png";
    }

    bool image_ready() {
        std::error_code ec;
        return std::filesystem::is_regular_file(image_path(), ec);
    }

    void show_message(const std::string& header, const std::string& text) {
        recompui::open_info_prompt(header, text, "OK", [] {}, recompui::ButtonStyle::Primary);
    }

    // The sky folder's rt64.json: sky.png replaces the stand-in, loaded
    // when the folder is (preload), at its own coordinates (no half-texel
    // shift).
    bool write_database() {
        char hash[32];
        std::snprintf(hash, sizeof(hash), "%016llx", (unsigned long long)btga::sky_texture_hash());
        const std::string json =
            "{\n"
            "  \"configuration\": {\n"
            "    \"autoPath\": \"rt64\",\n"
            "    \"configurationVersion\": 3,\n"
            "    \"defaultOperation\": \"preload\",\n"
            "    \"defaultShift\": \"none\",\n"
            "    \"hashVersion\": " + std::to_string(btga::sky_texture_hash_version()) + "\n"
            "  },\n"
            "  \"textures\": [\n"
            "    { \"path\": \"sky.png\", \"hashes\": { \"rt64\": \"" + std::string(hash) + "\" }, \"operation\": \"preload\", \"shift\": \"none\" }\n"
            "  ]\n"
            "}\n";
        std::ofstream out(sky_folder() / "rt64.json", std::ios::binary | std::ios::trunc);
        out << json;
        return static_cast<bool>(out);
    }

    // What the renderer draws: Custom Image only with a picture ready (else
    // Simple), and the sky folder loaded only then. `reload` loads it again
    // (a new picture).
    void apply(bool reload = false) {
        const bool custom = (mode == kCustom) && image_ready();
        std::filesystem::path folder;
        if (custom && write_database()) {
            folder = sky_folder();
        }
        if (reload || folder != loaded_folder) {
            loaded_folder = folder;
            recompui::renderer::set_game_texture_directory(folder);
        }
        btga::set_sky_mode(mode == kCustom ? (folder.empty() ? kSimple : kCustom) : (int)mode);
    }

    bool is_png(const std::vector<uint8_t>& bytes) {
        static const uint8_t signature[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };
        return bytes.size() >= 8 && std::memcmp(bytes.data(), signature, 8) == 0;
    }

    void append_bytes(void* context, void* data, int size) {
        auto* out = static_cast<std::vector<uint8_t>*>(context);
        const auto* bytes = static_cast<const uint8_t*>(data);
        out->insert(out->end(), bytes, bytes + size);
    }

    // The picture at `path` as the sky folder's sky.png. False, with
    // `error` for the player, if it can't be.
    bool install_image(const std::filesystem::path& path, std::string& error) {
        std::error_code ec;
        const uintmax_t size = std::filesystem::file_size(path, ec);
        if (ec || size == 0 || size > kMaxFileBytes) {
            error = ec ? "The file can't be read." : "The file is empty or too big.";
            return false;
        }
        std::vector<uint8_t> file(static_cast<size_t>(size));
        {
            std::ifstream in(path, std::ios::binary);
            if (!in.read(reinterpret_cast<char*>(file.data()), static_cast<std::streamsize>(file.size()))) {
                error = "The file can't be read.";
                return false;
            }
        }
        int width = 0, height = 0, channels = 0;
        if (!stbi_info_from_memory(file.data(), (int)file.size(), &width, &height, &channels)) {
            error = "This isn't a picture the game can read. Use a PNG or JPEG.";
            return false;
        }
        if (width < kMinWidth || height < kMinHeight) {
            error = "The picture is too small: at least " + std::to_string(kMinWidth) + " x " + std::to_string(kMinHeight) + ".";
            return false;
        }
        const bool sky_only = width >= 3 * height;
        const int out_width = width;
        const int out_height = sky_only ? width / 2 : height;
        if (out_width > kMaxWidth || out_height > kMaxHeight) {
            error = "The picture is too big: at most " + std::to_string(kMaxWidth) + " x " + std::to_string(kMaxHeight) +
                (sky_only ? " (a sky-only one is made twice as tall)." : ".");
            return false;
        }
        // Decoded whole, so one that can't be isn't installed (RT64 decodes
        // it the same way).
        stbi_uc* pixels = stbi_load_from_memory(file.data(), (int)file.size(), &width, &height, &channels, 4);
        if (pixels == nullptr) {
            error = "The picture can't be decoded: " + std::string(stbi_failure_reason() ? stbi_failure_reason() : "unknown error") + ".";
            return false;
        }
        std::vector<uint8_t> png;
        if (!sky_only && is_png(file)) {
            png = std::move(file);
        }
        else {
            std::vector<uint8_t> out;
            const uint8_t* rgba = pixels;
            if (sky_only) {
                // Straight up to the horizon in the top half (rows resampled
                // to its height), the bottom row below.
                out.resize((size_t)out_width * out_height * 4);
                const int top = out_height / 2;
                const size_t row = (size_t)out_width * 4;
                for (int y = 0; y < out_height; y++) {
                    uint8_t* dst = out.data() + (size_t)y * row;
                    if (y >= top || top < 2) {
                        std::memcpy(dst, pixels + (size_t)(height - 1) * row, row);
                        continue;
                    }
                    const double from = (double)y * (height - 1) / (top - 1);
                    const int y0 = (int)from, y1 = std::min(y0 + 1, height - 1);
                    const double f = from - y0;
                    const uint8_t* a = pixels + (size_t)y0 * row;
                    const uint8_t* b = pixels + (size_t)y1 * row;
                    for (size_t i = 0; i < row; i++) {
                        dst[i] = (uint8_t)(a[i] + (b[i] - a[i]) * f + 0.5);
                    }
                }
                rgba = out.data();
            }
            stbi_write_png_compression_level = 3;
            if (!stbi_write_png_to_func(append_bytes, &png, out_width, out_height, 4, rgba, out_width * 4)) {
                stbi_image_free(pixels);
                error = "The picture couldn't be converted.";
                return false;
            }
        }
        stbi_image_free(pixels);

        std::filesystem::create_directories(sky_folder(), ec);
        const std::filesystem::path temp = sky_folder() / "sky.png.new";
        {
            std::ofstream out(temp, std::ios::binary | std::ios::trunc);
            out.write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
            if (!out) {
                error = "The picture couldn't be saved in the sky folder.";
                return false;
            }
        }
        std::filesystem::rename(temp, image_path(), ec);
        if (ec) {
            std::filesystem::remove(temp, ec);
            error = "The picture couldn't be saved in the sky folder.";
            return false;
        }
        const std::u8string name = path.filename().u8string();
        std::fprintf(stderr, "[Sky] %s installed: %d x %d%s\n", reinterpret_cast<const char*>(name.c_str()), out_width, out_height,
            sky_only ? " (sky only, made 2:1)" : "");
        return true;
    }

    void choose_image() {
        recompui::file::open_file_dialog([](bool success, const std::filesystem::path& path) {
            if (!success) {
                return;
            }
            std::string error;
            if (!install_image(path, error)) {
                show_message("Sky Image", error);
                return;
            }
            // Custom Image from now on; the picture loaded again if it already was.
            mode = kCustom;
            recompui::config::get_graphics_config().update_option_value(sky_id, kCustom);
            apply(true);
            show_message("Sky Image", "The sky is now your picture (Sky: Custom Image). It shows in matches, "
                "not in netplay.");
        });
    }
}

void btga::config::add_sky_options(recomp::config::Config& graphics) {
    graphics.add_enum_option(
        sky_id,
        "Sky",
        "The sky behind the levels. <b>Original</b> is the game's plain colour. <b>Simple</b> gives it a soft "
        "gradient: the level's own colour at the horizon, a little deeper overhead. <b>Custom Image</b> shows "
        "your own picture (press Choose Sky Image): a panorama, about twice as wide as it's tall, like the sky "
        "panoramas and HDRI skies online; a picture of the sky alone, 3:1 or wider, fills the sky down to the "
        "horizon. Up to 8192 x 4096.<br/><br/>Netplay always shows the original sky.",
        { {kOriginal, "Original", "Original"}, {kSimple, "Simple", "Simple"}, {kCustom, "Custom", "Custom Image"} },
        kOriginal
    );
    recompui::config::add_option_button(sky_id, "Choose Sky Image", choose_image);

    // Also called when the saved settings load.
    graphics.add_option_change_callback(sky_id,
        [](recomp::config::ConfigValueVariant value, recomp::config::ConfigValueVariant, recomp::config::OptionChangeContext) {
            mode = std::get<uint32_t>(value);
            apply();
        });
}

#endif
