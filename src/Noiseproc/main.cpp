#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <iostream>
#include <numbers>
#include <png.h>
#include <vector>

namespace
{
    constexpr int width = 1920;
    constexpr int height = 1080;
    constexpr float pi = std::numbers::pi_v<float>;

    struct Pixel
    {
        std::uint8_t r;
        std::uint8_t g;
        std::uint8_t b;
        std::uint8_t a;
    };

    using Image = std::vector<Pixel>;

    struct Color
    {
        float r;
        float g;
        float b;
    };

    constexpr float clamp(const float value) noexcept
    {
        return std::clamp(value, 0.0f, 1.0f);
    }

    constexpr float mix(const float a, const float b, const float t) noexcept
    {
        return a + (b - a) * t;
    }

    constexpr float smoothstep(const float a, const float b, const float x) noexcept
    {
        const float t = clamp((x - a) / (b - a));
        return t * t * (3.0f - 2.0f * t);
    }

    constexpr std::uint32_t hash(std::uint32_t x) noexcept
    {
        x ^= x >> 16;
        x *= 0x7feb352d;
        x ^= x >> 15;
        x *= 0x846ca68b;
        x ^= x >> 16;
        return x;
    }

    float random(const int x, const int y) noexcept
    {
        const auto h = hash(
            static_cast<std::uint32_t>(x) * 0x9e3779b9u ^
            static_cast<std::uint32_t>(y) * 0x85ebca6bu ^
            0x12345678u
        );

        return static_cast<float>(h) / 4294967295.0f;
    }

    float noise(const float x, const float y) noexcept
    {
        const int ix = static_cast<int>(std::floor(x));
        const int iy = static_cast<int>(std::floor(y));

        const float fx = x - static_cast<float>(ix);
        const float fy = y - static_cast<float>(iy);

        const float sx = fx * fx * (3.0f - 2.0f * fx);
        const float sy = fy * fy * (3.0f - 2.0f * fy);

        const float a = random(ix, iy);
        const float b = random(ix + 1, iy);
        const float c = random(ix, iy + 1);
        const float d = random(ix + 1, iy + 1);

        return mix(mix(a, b, sx), mix(c, d, sx), sy);
    }

    float fbm(float x, float y) noexcept
    {
        float value = 0.0f;
        float amplitude = 0.5f;
        float total = 0.0f;

        for (int i = 0; i < 6; ++i)
        {
            value += noise(x, y) * amplitude;
            total += amplitude;

            x *= 2.03f;
            y *= 2.03f;
            amplitude *= 0.5f;
        }

        return value / total;
    }

    Color mix(const Color& a, const Color& b, const float t) noexcept
    {
        return {
            mix(a.r, b.r, t),
            mix(a.g, b.g, t),
            mix(a.b, b.b, t)
        };
    }

    Pixel pixel(const Color& color) noexcept
    {
        return {
            static_cast<std::uint8_t>(clamp(color.r) * 255.0f),
            static_cast<std::uint8_t>(clamp(color.g) * 255.0f),
            static_cast<std::uint8_t>(clamp(color.b) * 255.0f),
            255
        };
    }

    void blend(Image& image, const int x, const int y,
               const Color& color, const float alpha) noexcept
    {
        if (x < 0 || y < 0 || x >= width || y >= height)
            return;

        auto& p = image[static_cast<std::size_t>(y) * width + x];

        const float a = clamp(alpha);

        p.r = static_cast<std::uint8_t>(
            mix(p.r, color.r * 255.0f, a)
        );

        p.g = static_cast<std::uint8_t>(
            mix(p.g, color.g * 255.0f, a)
        );

        p.b = static_cast<std::uint8_t>(
            mix(p.b, color.b * 255.0f, a)
        );
    }

    void ellipse(Image& image, const float cx, const float cy,
                 const float rx, const float ry,
                 const Color& color, const float opacity)
    {
        const int x0 = std::max(0, static_cast<int>(cx - rx));
        const int x1 = std::min(width - 1, static_cast<int>(cx + rx));
        const int y0 = std::max(0, static_cast<int>(cy - ry));
        const int y1 = std::min(height - 1, static_cast<int>(cy + ry));

        for (int y = y0; y <= y1; ++y)
        {
            for (int x = x0; x <= x1; ++x)
            {
                const float dx = (x - cx) / rx;
                const float dy = (y - cy) / ry;

                const float distance = dx * dx + dy * dy;

                if (distance <= 1.0f)
                {
                    const float alpha =
                        opacity * smoothstep(1.0f, 0.65f, distance);

                    blend(image, x, y, color, alpha);
                }
            }
        }
    }

    void line(Image& image, const float x0, const float y0,
              const float x1, const float y1,
              const float thickness, const Color& color,
              const float opacity)
    {
        const float dx = x1 - x0;
        const float dy = y1 - y0;
        const float length_squared = dx * dx + dy * dy;

        if (length_squared < 0.001f)
            return;

        const int min_x = std::max(
            0, static_cast<int>(std::min(x0, x1) - thickness)
        );

        const int max_x = std::min(
            width - 1, static_cast<int>(std::max(x0, x1) + thickness)
        );

        const int min_y = std::max(
            0, static_cast<int>(std::min(y0, y1) - thickness)
        );

        const int max_y = std::min(
            height - 1, static_cast<int>(std::max(y0, y1) + thickness)
        );

        for (int y = min_y; y <= max_y; ++y)
        {
            for (int x = min_x; x <= max_x; ++x)
            {
                const float t = clamp(
                    ((x - x0) * dx + (y - y0) * dy) / length_squared
                );

                const float px = x0 + t * dx;
                const float py = y0 + t * dy;

                const float distance = std::hypot(x - px, y - py);

                if (distance < thickness)
                {
                    blend(
                        image,
                        x,
                        y,
                        color,
                        opacity * (1.0f - distance / thickness)
                    );
                }
            }
        }
    }

    void generate(Image& image)
    {
        constexpr Color sky_top{0.075f, 0.12f, 0.24f};
        constexpr Color sky_bottom{0.95f, 0.55f, 0.34f};
        constexpr Color mountain_color{0.15f, 0.20f, 0.28f};
        constexpr Color mountain_light{0.42f, 0.36f, 0.35f};
        constexpr Color water_color{0.075f, 0.22f, 0.27f};

        for (int y = 0; y < height; ++y)
        {
            const float ny = static_cast<float>(y) / height;

            for (int x = 0; x < width; ++x)
            {
                const float nx = static_cast<float>(x) / width;

                const float broad = fbm(nx * 5.0f, ny * 4.0f);
                const float detail = fbm(nx * 65.0f, ny * 65.0f);
                const float fine = noise(nx * 900.0f, ny * 900.0f);

                const float horizon =
                    0.43f + (fbm(nx * 5.0f, 1.7f) - 0.5f) * 0.15f;

                const float foreground =
                    0.78f + (fbm(nx * 8.0f, 3.2f) - 0.5f) * 0.10f;

                Color color{};

                if (ny < horizon)
                {
                    const float t = ny / horizon;

                    color = mix(sky_top, sky_bottom, t);

                    const float cloud = smoothstep(
                        0.57f, 0.78f,
                        fbm(nx * 11.0f, ny * 12.0f)
                    );

                    const float cloud_mask =
                        cloud * (1.0f - smoothstep(0.32f, 0.46f, ny));

                    color = mix(
                        color,
                        {0.92f, 0.79f, 0.68f},
                        cloud_mask * 0.65f
                    );
                }
                else if (ny < foreground)
                {
                    const float mountain =
                        smoothstep(horizon, foreground, ny);

                    color = mix(
                        mountain_light,
                        mountain_color,
                        mountain
                    );

                    color = mix(
                        color,
                        {0.10f, 0.15f, 0.20f},
                        broad * 0.35f
                    );

                    color = mix(
                        color,
                        {0.65f, 0.53f, 0.43f},
                        detail * 0.12f
                    );
                }
                else
                {
                    const float water_detail =
                        0.5f + 0.5f * std::sin(
                            ny * 950.0f + broad * 18.0f
                        );

                    color = water_color;

                    color = mix(
                        color,
                        {0.24f, 0.38f, 0.39f},
                        water_detail * 0.35f
                    );

                    color = mix(
                        color,
                        {0.06f, 0.12f, 0.16f},
                        broad * 0.30f
                    );
                }

                const float grain = (fine - 0.5f) * 0.035f;

                color.r += grain;
                color.g += grain;
                color.b += grain;

                image[static_cast<std::size_t>(y) * width + x] =
                    pixel(color);
            }
        }
    }

    void decorate(Image& image)
    {
        const Color sun_color{1.0f, 0.78f, 0.52f};
        const Color dark{0.035f, 0.075f, 0.09f};
        const Color foliage{0.10f, 0.19f, 0.15f};
        const Color light_foliage{0.28f, 0.36f, 0.23f};

        const float sun_x = width * 0.72f;
        const float sun_y = height * 0.31f;

        ellipse(
            image,
            sun_x,
            sun_y,
            850.0f,
            850.0f,
            sun_color,
            0.045f
        );

        ellipse(
            image,
            sun_x,
            sun_y,
            480.0f,
            480.0f,
            sun_color,
            0.12f
        );

        ellipse(
            image,
            sun_x,
            sun_y,
            290.0f,
            290.0f,
            sun_color,
            0.95f
        );

        for (int i = 0; i < 1800; ++i)
        {
            const float rx = random(i, 17);
            const float ry = random(i, 29);

            const float x = rx * width;
            const float y = height * (0.12f + ry * 0.30f);

            const float radius = 12.0f + random(i, 41) * 95.0f;

            const float opacity = 0.025f + random(i, 53) * 0.045f;

            ellipse(
                image,
                x,
                y,
                radius * 2.0f,
                radius * 0.38f,
                {0.95f, 0.72f, 0.58f},
                opacity
            );
        }

        for (int i = 0; i < 900; ++i)
        {
            const float x = random(i, 71) * width;
            const float y = height * (0.80f + random(i, 83) * 0.20f);

            const float radius = 10.0f + random(i, 97) * 110.0f;

            ellipse(
                image,
                x,
                y,
                radius,
                radius * (0.3f + random(i, 101) * 0.8f),
                random(i, 113) > 0.5f ? foliage : light_foliage,
                0.15f + random(i, 127) * 0.20f
            );
        }

        for (int i = 0; i < 180; ++i)
        {
            const float x = random(i, 137) * width;
            const float y = height * (0.77f + random(i, 139) * 0.22f);

            const float length = 80.0f + random(i, 149) * 500.0f;
            const float angle = -0.9f + random(i, 151) * 1.8f;

            const float end_x = x + std::cos(angle) * length;
            const float end_y = y - std::sin(angle) * length;

            line(
                image,
                x,
                y,
                end_x,
                end_y,
                3.0f + random(i, 157) * 8.0f,
                dark,
                0.65f
            );

            for (int j = 0; j < 8; ++j)
            {
                const float t = random(i * 17 + j, 163);

                const float lx = mix(x, end_x, t);
                const float ly = mix(y, end_y, t);

                const float radius = 12.0f + random(i * 23 + j, 167) * 42.0f;

                ellipse(
                    image,
                    lx,
                    ly,
                    radius,
                    radius * 0.45f,
                    random(i * 31 + j, 173) > 0.5f
                        ? foliage
                        : light_foliage,
                    0.65f
                );
            }
        }
    }

    bool save_png(const Image& image, const char* filename)
    {
        png_image output{};

        output.version = PNG_IMAGE_VERSION;
        output.width = width;
        output.height = height;
        output.format = PNG_FORMAT_RGBA;

        const bool success = png_image_write_to_file(
            &output,
            filename,
            0,
            image.data(),
            0,
            nullptr
        ) != 0;

        if (!success)
            std::cerr << "PNG error: " << output.message << '\n';

        return success;
    }
}

int main()
{
    try
    {
        Image image(
            static_cast<std::size_t>(width) * height
        );

        std::cout << "Generating " << width << "x" << height << " image...\n";

        generate(image);
        decorate(image);

        if (!save_png(image, "test_image.png"))
            return 1;

        std::cout << "Created test_image.png\n";
        return 0;
    }
    catch (const std::exception& e)
    {
        std::cerr << "Error: " << e.what() << '\n';
        return 1;
    }
}