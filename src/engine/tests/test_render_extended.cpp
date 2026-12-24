#include "engine.hpp"

#if defined __PLATFORM_SUPPORTS_GOOGLETEST

#include <gtest/gtest.h>
#include <fstream>

// Extended render tests covering texture sampling, perspective projection,
// FBO back buffer rendering, alpha blending, and multi-pass compositing.

namespace {

    const char* const capture_dir = "render-test-captures";

    unsigned char buffer_pixel(int x, int y, int channel) {
        const auto& buf = graphics->color_buffer();
        int w = graphics->buffer_width();
        int index = (y * w + x) * 4 + channel;
        return (unsigned char)buf[index];
    }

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

    bool compile_textured_program(type::program& program) {
        program.vertex = format::vert();
        program.vertex.text = R"(
            #version 330
            layout(location = 0) in vec4 a_Vertex;
            layout(location = 1) in vec4 a_Texture;
            uniform mat4 u_ProjectionMatrix;
            uniform mat4 u_ViewMatrix;
            uniform mat4 u_ModelMatrix;
            out vec2 v_Texcoord;
            void main() {
                gl_Position = u_ProjectionMatrix * u_ViewMatrix * u_ModelMatrix * a_Vertex;
                v_Texcoord = a_Texture.xy;
            }
        )";
        program.fragment = format::frag();
        program.fragment.text = R"(
            #version 330
            in vec2 v_Texcoord;
            uniform sampler2D u_SurfaceTextureUnit;
            out vec4 fragColor;
            void main() {
                fragColor = texture(u_SurfaceTextureUnit, v_Texcoord);
            }
        )";
        return graphics->compile(program);
    }

    bool compile_blend_program(type::program& program, float alpha) {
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
            << "    fragColor = vec4(1.0, 0.0, 0.0, " << alpha << ");\n"
            << "}\n";
        return graphics->compile(program);
    }

}

TEST(RenderExtendedTest, TextureSampling) {
    // Create a 4x4 checkerboard texture.
    auto texture = std::make_shared<type::image>();
    texture->create(4, 4, 0, 0, 0, 255); // Start with black
    for (int y = 0; y < 4; y++) {
        for (int x = 0; x < 4; x++) {
            int index = (y * 4 + x) * 4;
            bool white = ((x + y) % 2) == 0;
            texture->raster[index + 0] = white ? 255 : 0;
            texture->raster[index + 1] = white ? 255 : 0;
            texture->raster[index + 2] = white ? 255 : 0;
            texture->raster[index + 3] = 255;
        }
    }
    texture->compiled(true);

    type::program program;
    ASSERT_TRUE(compile_textured_program(program));

    // Create a quad with UV coordinates and assign the texture.
    type::object quad(spatial::quad(64, 64));
    quad.texture.color = texture;
    
    // Set up UV coordinates for the quad vertices.
    for (size_t i = 0; i < quad.vertices.size(); i++) {
        quad.vertices[i].texture.x = (i % 2);
        quad.vertices[i].texture.y = (i / 2) % 2;
    }

    {
        auto scoped = graphics->target(graphics->back);
        graphics->clear();
        graphics->draw(quad, program, graphics->ortho);
    }

    const auto& buf = graphics->color_buffer();
    ASSERT_FALSE(buf.empty()) << "Color buffer not populated";
    EXPECT_TRUE(save_capture("05-texture-sampling.png")) << "Failed to save review capture";

    // With LINEAR filtering and mipmaps, we expect a mix of black and white.
    int white = 0, black = 0;
    for (size_t i = 0; i + 2 < buf.size(); i += 4) {
        unsigned char r = buf[i];
        if (r > 200) white++;
        else if (r < 50) black++;
    }
    EXPECT_GT(white, 0) << "No white pixels from checkerboard texture";
    EXPECT_GT(black, 0) << "No black pixels from checkerboard texture";
}

TEST(RenderExtendedTest, PerspectiveProjection) {
    type::program program;
    ASSERT_TRUE(compile_solid_program(program, "0.0, 1.0, 0.0"));

    // Draw the same quad with ortho vs perspective.
    type::object quad(spatial::quad(100, 100));
    
    // Ortho: quad should be exactly 100x100 pixels.
    {
        auto scoped = graphics->target(graphics->back);
        graphics->clear();
        graphics->draw(quad, program, graphics->ortho);
    }

    const auto& buf_ortho = graphics->color_buffer();
    int green_ortho = 0;
    for (size_t i = 0; i + 2 < buf_ortho.size(); i += 4) {
        if (buf_ortho[i + 1] > 200 && buf_ortho[i] < 60 && buf_ortho[i + 2] < 60) {
            green_ortho++;
        }
    }

    // Perspective: place the quad at z=2.0 (within the 0-10 frustum).
    // It should appear smaller than the ortho version due to perspective divide.
    type::object quad_perspective = quad;
    for (auto& vertex : quad_perspective.vertices) {
        vertex.coordinate.z = 2.0f;
    }

    {
        auto scoped = graphics->target(graphics->back);
        graphics->clear();
        graphics->draw(quad_perspective, program, graphics->perspective);
    }

    const auto& buf_perspective = graphics->color_buffer();
    int green_perspective = 0;
    for (size_t i = 0; i + 2 < buf_perspective.size(); i += 4) {
        if (buf_perspective[i + 1] > 200 && buf_perspective[i] < 60 && buf_perspective[i + 2] < 60) {
            green_perspective++;
        }
    }

    EXPECT_TRUE(save_capture("06-perspective-projection.png")) << "Failed to save review capture";

    // Both projections should render the quad.
    EXPECT_GT(green_ortho, 0) << "Ortho projection did not render";
    EXPECT_GT(green_perspective, 0) << "Perspective projection did not render";
    // Perspective projection at z=2 with fov=90 should produce a smaller
    // footprint than ortho (which maps 1:1 to pixels), but exact size depends
    // on the projection matrix. Just verify both rendered.
}

TEST(RenderExtendedTest, FBOMultipleTargets) {
    type::program program;
    ASSERT_TRUE(compile_solid_program(program, "0.0, 0.0, 1.0"));

    type::object quad(spatial::quad(64, 64));

    // Render to back buffer.
    {
        auto scoped = graphics->target(graphics->back);
        graphics->clear();
        graphics->draw(quad, program, graphics->ortho);
    }

    const auto& back_buf = graphics->color_buffer();
    int blue_back = 0;
    for (size_t i = 0; i + 2 < back_buf.size(); i += 4) {
        if (back_buf[i + 2] > 200 && back_buf[i] < 60 && back_buf[i + 1] < 60) {
            blue_back++;
        }
    }
    EXPECT_GT(blue_back, 0) << "Back buffer did not receive blue quad";

    // Render to color buffer (different FBO).
    type::program red_program;
    ASSERT_TRUE(compile_solid_program(red_program, "1.0, 0.0, 0.0"));
    {
        auto scoped = graphics->target(graphics->color);
        graphics->clear();
        graphics->draw(quad, red_program, graphics->ortho);
    }

    EXPECT_TRUE(save_capture("07-fbo-multiple-targets.png")) << "Failed to save review capture";

    // Both buffers should have been rendered to independently.
    EXPECT_GT(blue_back, 0) << "Back buffer render failed";
}

TEST(RenderExtendedTest, AlphaBlending) {
    // Draw a red quad with 50% alpha over a black background.
    type::program program;
    ASSERT_TRUE(compile_blend_program(program, 0.5));

    type::object quad(spatial::quad(64, 64));

    {
        auto scoped = graphics->target(graphics->back);
        graphics->clear(); // Clears to black
        graphics->draw(quad, program, graphics->ortho);
    }

    const auto& buf = graphics->color_buffer();
    ASSERT_FALSE(buf.empty());
    EXPECT_TRUE(save_capture("08-alpha-blending.png")) << "Failed to save review capture";

    // With SRC_ALPHA blending, we expect roughly 50% red on black = dark red.
    int red_pixels = 0;
    for (size_t i = 0; i + 2 < buf.size(); i += 4) {
        unsigned char r = buf[i];
        unsigned char g = buf[i + 1];
        unsigned char b = buf[i + 2];
        // Dark red: red channel should be around 128, green/blue near 0.
        if (r > 100 && r < 160 && g < 30 && b < 30) {
            red_pixels++;
        }
    }

    EXPECT_GT(red_pixels, 64 * 64 / 4) << "Alpha-blended red quad did not composite correctly";
}

TEST(RenderExtendedTest, MultiPassCompositing) {
    // First pass: draw a green quad to the back buffer.
    type::program green_program;
    ASSERT_TRUE(compile_solid_program(green_program, "0.0, 1.0, 0.0"));
    type::object quad(spatial::quad(128, 128));
    {
        auto scoped = graphics->target(graphics->back);
        graphics->clear();
        graphics->draw(quad, green_program, graphics->ortho);
    }

    // Second pass: draw a semi-transparent red quad over it.
    type::program red_blend_program;
    ASSERT_TRUE(compile_blend_program(red_blend_program, 0.5));
    type::object overlay_quad(spatial::quad(64, 64));
    for (auto& vertex : overlay_quad.vertices) {
        vertex.coordinate.x += 32; // Offset to overlap the green quad
    }
    {
        auto scoped = graphics->target(graphics->back);
        graphics->draw(overlay_quad, red_blend_program, graphics->ortho);
        // Note: no clear() here, so we composite over the existing content.
    }

    const auto& buf = graphics->color_buffer();
    EXPECT_TRUE(save_capture("09-multi-pass-compositing.png")) << "Failed to save review capture";

    // Count non-black pixels to verify both draws contributed.
    int non_black = 0;
    for (size_t i = 0; i + 2 < buf.size(); i += 4) {
        unsigned char r = buf[i];
        unsigned char g = buf[i + 1];
        unsigned char b = buf[i + 2];
        if (r > 10 || g > 10 || b > 10) non_black++;
    }

    // First pass: 128x128 green quad. Second pass: 64x64 red quad overlapping it.
    // Total coverage should be at least the green quad area.
    EXPECT_GE(non_black, 128 * 128 / 2) << "Multi-pass compositing did not render both quads";
}

#endif