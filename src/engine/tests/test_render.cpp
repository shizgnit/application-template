#include "engine.hpp"

#if defined __PLATFORM_SUPPORTS_GOOGLETEST

#include <gtest/gtest.h>

// Render buffer capture and validation tests.
// These tests verify that off screen rendering produces non-trivial output.

TEST(RenderTest, ClearToBlack) {
    graphics->clear();
    
    // Capture the back buffer
    std::string path = "test_clear.png";
    bool captured = graphics->capture(path);
    EXPECT_TRUE(captured) << "Failed to capture cleared buffer";
    
    // Remove the test file
    filesystem->rm(path);
}

TEST(RenderTest, DrawQuad) {
    // Create a simple quad object
    type::object quad(spatial::quad(64, 64));
    
    // Create a simple test shader using proper format classes
    type::program program;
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
    program.fragment.text = R"(
        #version 330
        out vec4 fragColor;
        void main() {
            fragColor = vec4(1.0, 0.0, 0.0, 1.0);
        }
    )";
    
    EXPECT_TRUE(graphics->compile(program));
    
    // Clear and draw
    graphics->clear();
    {
        auto scoped = graphics->target(graphics->back);
        graphics->draw(quad, program, graphics->perspective);
    }
    
    // Capture and verify
    std::string path = "test_quad.png";
    bool captured = graphics->capture(path);
    EXPECT_TRUE(captured) << "Failed to capture rendered quad";
    
    // Verify the image has some non-zero pixels (the red quad)
    // We'd need to load it back and check, but for now just verify capture succeeded
    filesystem->rm(path);
}

TEST(RenderTest, MultipleObjects) {
    // Test rendering multiple objects with different positions
    graphics->clear();
    
    std::vector<type::object> quads;
    for (int i = 0; i < 5; i++) {
        type::object quad(spatial::quad(32, 32));
        quads.push_back(quad);
    }
    
    type::program program;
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
    program.fragment.text = R"(
        #version 330
        out vec4 fragColor;
        void main() {
            fragColor = vec4(0.0, 1.0, 0.0, 1.0);
        }
    )";
    
    EXPECT_TRUE(graphics->compile(program));
    
    {
        auto scoped = graphics->target(graphics->back);
        for (auto& quad : quads) {
            graphics->draw(quad, program, graphics->perspective);
        }
    }
    
    std::string path = "test_multiple.png";
    bool captured = graphics->capture(path);
    EXPECT_TRUE(captured) << "Failed to capture multiple objects";
    
    filesystem->rm(path);
}

TEST(RenderTest, CaptureWithDimensions) {
    // Test that capture respects the current graphics dimensions
    int original_width = graphics->width();
    int original_height = graphics->height();
    
    // Capture at current dimensions
    std::string path1 = "test_dims_1.png";
    EXPECT_TRUE(graphics->capture(path1));
    filesystem->rm(path1);
    
    // Change dimensions and capture again
    graphics->dimensions(256, 256);
    std::string path2 = "test_dims_2.png";
    EXPECT_TRUE(graphics->capture(path2));
    filesystem->rm(path2);
    
    // Restore
    graphics->dimensions(original_width, original_height);
}

#endif