#include "engine.hpp"

#if defined __PLATFORM_SUPPORTS_GOOGLETEST

#include <gtest/gtest.h>
#include <fstream>

// Render buffer capture and validation tests.
//
// These tests exercise the off screen color buffer pipeline end to end:
// render into the back buffer FBO, let the scoped target release trigger
// the glReadPixels collector, and assert on the actual pixel contents
// (colors, coverage, and dimensions) - not just that a file was written.

namespace {

    // Persistent folder for review artifacts; relative to the test working directory.
    const char* const capture_dir = "render-test-captures";

    // Read a pixel from the graphics color buffer (RGBA, bottom-up from glReadPixels).
    unsigned char buffer_pixel(int x, int y, int channel) {
        const auto& buf = graphics->color_buffer();
        int w = graphics->buffer_width();
        int index = (y * w + x) * 4 + channel;
        return (unsigned char)buf[index];
    }

    // Write the current color buffer to disk as a review artifact.
    // The glReadPixels buffer is bottom-up, so rows are flipped to the
    // top-down layout expected by image viewers.
    bool save_capture(const std::string& name) {
        filesystem->mkdir(capture_dir);
        const auto& buf = graphics->color_buffer();
        if (buf.empty()) {
            return false;
        }
        int w = graphics->buffer_width();
        int h = graphics->buffer_height();
        std::vector<unsigned char> flipped(buf.size());
        size_t row = (size_t)w * 4;
        for (int y = 0; y < h; y++) {
            memcpy(&flipped[(size_t)y * row], &buf[(size_t)(h - 1 - y) * row], row);
        }
        std::string path = utilities::string() << capture_dir << "/" << name;
        // Force truecolor+alpha output: lodepng's default auto_convert would
        // shrink flat-color images to palette/grayscale variants.
        lodepng::State state;
        state.encoder.auto_convert = 0;
        std::vector<unsigned char> encoded;
        if (lodepng::encode(encoded, flipped, (unsigned)w, (unsigned)h, state) != 0) {
            return false;
        }
        std::ofstream file(path, std::ios::binary);
        file.write((const char*)encoded.data(), (std::streamsize)encoded.size());
        return file.good();
    }

    // Compile a flat-color fragment shader program for test geometry.
    bool compile_solid_program(type::program& program, const char* rgb) {
        program.vertex = format::vert();
        program.vertex.text = R"(
            #version 330
            layout(location = 0) in vec2 a_Vertex;
            uniform mat4 u_ProjectionMatrix;
            uniform mat4 u_ViewMatrix;
            uniform mat4 u_ModelMatrix;
            void main() {
                gl_Position = u_ProjectionMatrix * u_ViewMatrix * u_ModelMatrix * vec4(a_Vertex, 0.0, 1.0);
            }
        )";
        program.fragment = format::frag();
        program.fragment.text = utilities::string()
            << "#version 330\n"
            << "out vec4 fragColor;\n"
            << "void main() {\n"
            << "    fragColor = vec4(" << rgb << ", 1.0);\n"
            << "}\n";
        return graphics->compile(program);
    }

}

TEST(RenderTest, ClearToBlack) {
    // Clear the back buffer through a scoped target so the collector
    // reads back the cleared raster, then verify every pixel is black.
    {
        auto scoped = graphics->target(graphics->back);
        graphics->clear();
    }

    const auto& buf = graphics->color_buffer();
    ASSERT_FALSE(buf.empty()) << "Color buffer not populated after target release";
    EXPECT_TRUE(save_capture("01-clear-to-black.png")) << "Failed to save review capture";

    int non_black = 0;
    for (size_t i = 0; i + 2 < buf.size(); i += 4) {
        if (buf[i] != 0 || buf[i + 1] != 0 || buf[i + 2] != 0) {
            non_black++;
        }
    }
    EXPECT_EQ(non_black, 0) << "Cleared buffer should be entirely black";
}

TEST(RenderTest, DrawQuad) {
    type::program program;
    ASSERT_TRUE(compile_solid_program(program, "1.0, 0.0, 0.0"));

    // quad(w,h) spans 0..w, 0..h, and ortho maps that space to pixels,
    // so a 64x64 quad at the origin rasterizes into the lower-left corner.
    type::object quad(spatial::quad(64, 64));

    {
        auto scoped = graphics->target(graphics->back);
        graphics->clear();
        graphics->draw(quad, program, graphics->ortho);
    }

    const auto& buf = graphics->color_buffer();
    ASSERT_FALSE(buf.empty()) << "Color buffer not populated";
    EXPECT_TRUE(save_capture("02-draw-quad.png")) << "Failed to save review capture";

    // The red quad must actually appear in the color buffer.
    int w = graphics->buffer_width();
    int h = graphics->buffer_height();
    int red = 0;
    int min_x = w, max_x = -1;
    int min_y = h, max_y = -1;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            unsigned char r = buffer_pixel(x, y, 0);
            unsigned char g = buffer_pixel(x, y, 1);
            unsigned char b = buffer_pixel(x, y, 2);
            if (r > 200 && g < 60 && b < 60) {
                red++;
                if (x < min_x) min_x = x;
                if (x > max_x) max_x = x;
                if (y < min_y) min_y = y;
                if (y > max_y) max_y = y;
            }
        }
    }

    // Full 64x64 coverage minus edge/antialiasing tolerance.
    EXPECT_GE(red, 64 * 64 / 2) << "Red quad did not rasterize into the color buffer";
    EXPECT_LE(red, 64 * 64 * 2) << "Too many red pixels for a 64x64 quad";
    if (red > 0) {
        EXPECT_LE(max_x - min_x, 64) << "Red pixels spread wider than the quad";
        EXPECT_LE(max_y - min_y, 64) << "Red pixels spread taller than the quad";
    }

    // The rest of the frame must still be the cleared black background.
    int total = w * h;
    EXPECT_GT(total - red, total / 2) << "Background should dominate the frame";
}

TEST(RenderTest, MultipleObjects) {
    type::program program;
    ASSERT_TRUE(compile_solid_program(program, "0.0, 1.0, 0.0"));

    // Five 32x32 quads laid out along the bottom of the viewport.
    std::vector<type::object> quads;
    std::vector<spatial::matrix> models;
    for (int i = 0; i < 5; i++) {
        quads.push_back(type::object(spatial::quad(32, 32)));
        models.push_back(spatial::matrix().translate(spatial::vector((float)(i * 48), 0.0f, 0.0f)));
    }

    {
        auto scoped = graphics->target(graphics->back);
        graphics->clear();
        for (unsigned int i = 0; i < quads.size(); i++) {
            graphics->draw(quads[i], program, graphics->ortho, spatial::matrix(), models[i]);
        }
    }

    const auto& buf = graphics->color_buffer();
    ASSERT_FALSE(buf.empty()) << "Color buffer not populated";
    EXPECT_TRUE(save_capture("03-multiple-objects.png")) << "Failed to save review capture";

    int green = 0;
    for (size_t i = 0; i + 2 < buf.size(); i += 4) {
        unsigned char r = buf[i];
        unsigned char g = buf[i + 1];
        unsigned char b = buf[i + 2];
        if (g > 200 && r < 60 && b < 60) {
            green++;
        }
    }

    // 5 * 32 * 32 = 5120 pixels, minus edge/antialiasing tolerance.
    EXPECT_GE(green, 5 * 32 * 32 / 2) << "Green quads did not rasterize into the color buffer";
    EXPECT_LE(green, 5 * 32 * 32 * 2) << "Too many green pixels for five 32x32 quads";
}

TEST(RenderTest, CaptureWithDimensions) {
    // Verify the color buffer matches the current dimensions, then resize
    // and verify it matches the new dimensions.
    int original_width = graphics->width();
    int original_height = graphics->height();

    const auto& buf1 = graphics->color_buffer();
    EXPECT_EQ((int)buf1.size(), original_width * original_height * 4);
    EXPECT_EQ(graphics->buffer_width(), original_width);
    EXPECT_EQ(graphics->buffer_height(), original_height);

    graphics->dimensions(256, 256);
    const auto& buf2 = graphics->color_buffer();
    EXPECT_EQ((int)buf2.size(), 256 * 256 * 4);
    EXPECT_EQ(graphics->buffer_width(), 256);
    EXPECT_EQ(graphics->buffer_height(), 256);

    // Render at the new size so the review artifact shows real content.
    type::program program;
    ASSERT_TRUE(compile_solid_program(program, "0.0, 0.0, 1.0"));
    type::object quad(spatial::quad(128, 128));
    {
        auto scoped = graphics->target(graphics->back);
        graphics->clear();
        graphics->draw(quad, program, graphics->ortho);
    }
    EXPECT_TRUE(save_capture("04-dimensions-256.png")) << "Failed to save review capture";

    // Restore
    graphics->dimensions(original_width, original_height);
}

#endif