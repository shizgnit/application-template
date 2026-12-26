/*
================================================================================
  Copyright (c) 2023, Pandemos
  All rights reserved.
  Redistribution and use in source and binary forms, with or without
  modification, are permitted provided that the following conditions are met:
  * Redistributions of source code must retain the above copyright notice, this
    list of conditions and the following disclaimer.
  * Redistributions in binary form must reproduce the above copyright notice,
    this list of conditions and the following disclaimer in the documentation
    and/or other materials provided with the distribution.
  * Neither the name of the organization nor the names of its contributors may
    be used to endorse or promote products derived from this software without
    specific prior written permission.
  THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
  AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
  IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
  DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE
  FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
  DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
  SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
  CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
  OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
  OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
================================================================================
*/

#include "engine.hpp"
#include <fstream>
#include <mutex>

#if defined __PLATFORM_SUPPORTS_OPENGL

std::string glGetErrorString(GLenum err) {
    std::stringstream str;
    str << err;
    switch (err) {
        case GL_NO_ERROR: return "GL_NO_ERROR(" + str.str() + ")";
        case GL_INVALID_ENUM: return "GL_INVALID_ENUM(" + str.str() + ")";
        case GL_INVALID_VALUE: return "GL_INVALID_VALUE(" + str.str() + ")";
        case GL_INVALID_OPERATION: return "GL_INVALID_OPERATION(" + str.str() + ")";
        case GL_OUT_OF_MEMORY: return "GL_OUT_OF_MEMORY(" + str.str() + ")";
        case GL_INVALID_FRAMEBUFFER_OPERATION: return "GL_INVALID_FRAMEBUFFER_OPERATION(" + str.str() + ")";
        case GL_FRAMEBUFFER_UNDEFINED: return "GL_FRAMEBUFFER_UNDEFINED(" + str.str() + ")";
        case GL_FRAMEBUFFER_INCOMPLETE_ATTACHMENT: return "GL_FRAMEBUFFER_INCOMPLETE_ATTACHMENT(" + str.str() + ")";
        case GL_FRAMEBUFFER_INCOMPLETE_MISSING_ATTACHMENT: return "GL_FRAMEBUFFER_INCOMPLETE_MISSING_ATTACHMENT(" + str.str() + ")";
        case GL_FRAMEBUFFER_UNSUPPORTED: return "GL_FRAMEBUFFER_UNSUPPORTED(" + str.str() + ")";
        case GL_FRAMEBUFFER_INCOMPLETE_MULTISAMPLE: return "GL_FRAMEBUFFER_INCOMPLETE_MULTISAMPLE(" + str.str() + ")";
        default:
            return "GL_ERROR(" + str.str() + ")";
    }
}


static GLint defaultFramebuffer = 0;

bool implementation::opengl::fbo::deinit() {
    TRACE_SCOPE;

    if (context.render) {
        //GL_TEST(glBindRenderbuffer(GL_RENDERBUFFER, context.render));
        //GL_TEST(glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, 0));
        GL_TEST(glDeleteRenderbuffers(1, &context.render));
    }
    if (context.frame) {
        //GL_TEST(glBindFramebuffer(GL_FRAMEBUFFER, context.frame));
        //GL_TEST(glFramebufferTexture2D(GL_FRAMEBUFFER, allocation, GL_TEXTURE_2D, 0, 0));
        GL_TEST(glDeleteFramebuffers(1, &context.frame));
    }
    return true;
}

bool implementation::opengl::fbo::init(type::object& object, platform::graphics *ref, bool depth, unsigned char *collector) {
    TRACE_SCOPE;

    if (allocation == 0) {
        allocation = object.texture.depth ? GL_DEPTH_ATTACHMENT : attachments().allocate();
        if (allocation == 0 || object.texture.color == NULL) {
            return false;
        }
    }

    collect = collector;

    parent = ref;

    // The GL texture backing this object's raster may not exist yet (e.g. the
    // object was just created as an offscreen render target). Upload it now so
    // the framebuffer attachment below is valid; glFramebufferTexture2D with a
    // zero name would leave an incomplete attachment and later reads would fault.
    if (object.texture.color->resource == NULL || object.texture.color->resource->context == 0) {
        if (parent != NULL) {
            parent->compile(object.texture);
        }
    }
    if (object.texture.color->resource == NULL || object.texture.color->resource->context == 0) {
        GL_REPORT_ERROR("fbo::init", "object texture has no GL resource");
        return false;
    }

    GL_TEST(glGenFramebuffers(1, &context.frame));
    GL_TEST(glBindFramebuffer(GL_FRAMEBUFFER, context.frame));
    GL_TEST(glFramebufferTexture2D(GL_FRAMEBUFFER, allocation, GL_TEXTURE_2D, object.texture.color->resource->context, 0));

    GL_TEST(glGenRenderbuffers(1, &context.render));
    GL_TEST(glBindRenderbuffer(GL_RENDERBUFFER, context.render));
    GL_TEST(glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT16, object.texture.color->properties.width, object.texture.color->properties.height));
    GL_TEST(glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, context.render));

    int status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        GL_REPORT_ERROR("glCheckFramebufferStatus", glGetErrorString(status));
    }

    GL_TEST(glBindRenderbuffer(GL_RENDERBUFFER, 0));
    GL_TEST(glBindFramebuffer(GL_FRAMEBUFFER, defaultFramebuffer));

    target = &object;

    return true;
}

void implementation::opengl::fbo::enable(bool clear) {
    TRACE_SCOPE;

    if (target == NULL) {
        return;
    }
    GL_TEST(glBindFramebuffer(GL_FRAMEBUFFER, context.frame));
    GL_TEST(glBindRenderbuffer(GL_RENDERBUFFER, context.render));

    //if(parent->width() != target->texture.color->properties.width || parent->height() != target->texture.color->properties.height) {
        GL_TEST(glViewport(0, 0, target->texture.color->properties.width, target->texture.color->properties.height));
    //}
    GL_TEST(glClear(clear ? GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT : GL_DEPTH_BUFFER_BIT));
}

void implementation::opengl::fbo::disable() {
    TRACE_SCOPE;

    if (target == NULL || target->texture.color == NULL) {
        return;
    }

    // Currently all rendering is done to the mipmap level 0... copy it out after every render.
    // The back buffer is excluded: it is the display target and application code may
    // render into it (as scratch space) from threads other than the render thread.
    // Auto-reading it back here would interleave GL commands across threads and corrupt
    // the Metal translator's encoder state. Use graphics::readback() for explicit reads.
    if (collect != NULL && target != &parent->back) {
        auto now = std::chrono::system_clock::now().time_since_epoch();
        auto delta = std::chrono::duration<double>(now - timestamp).count();
        //if (delta >= parent->latency) {
            GL_TEST(glReadPixels(0, 0, target->texture.color->properties.width, target->texture.color->properties.height, GL_RGBA, GL_UNSIGNED_BYTE, collect));
            timestamp = std::chrono::system_clock::now().time_since_epoch();
        //}
#ifdef __PLATFORM_SUPPORTS_PBO
        if(pbo) {
            GL_TEST(glGenBuffers(w * h * 4, &pbo));
            glBindBuffer(GL_PIXEL_PACK_BUFFER, pbo);
            GL_TEST(glReadPixels(0, 0, target->texture.color->properties.width, target->texture.color->properties.height, GL_RGBA, GL_UNSIGNED_BYTE, collect));
        }
        if (pbo) {
            GLubyte* ptr = (GLubyte*)glMapBuffer(GL_PIXEL_PACK_BUFFER, GL_READ_ONLY);
            if (ptr) {
                glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
                pbo = 0;
                glBindBuffer(GL_PIXEL_PACK_BUFFER, pbo);
            }
        }
#endif
    }
    if (!target->texture.depth && target->texture.color->resource != NULL && target->texture.color->resource->context) {
        GL_TEST(glBindTexture(GL_TEXTURE_2D, target->texture.color->resource->context));
        GL_TEST(glGenerateMipmap(GL_TEXTURE_2D));
        GL_TEST(glBindTexture(GL_TEXTURE_2D, 0));
    }
    GL_TEST(glBindRenderbuffer(GL_RENDERBUFFER, 0));
    GL_TEST(glBindFramebuffer(GL_FRAMEBUFFER, defaultFramebuffer));

    //if(parent->width() != target->texture.color->properties.width || parent->height() != target->texture.color->properties.height) {
        GL_TEST(glViewport(0, 0, parent->width(), parent->height()));
    //}
    
    int status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        GL_REPORT_ERROR("glCheckFramebufferStatus", glGetErrorString(status));
    }
}

void implementation::opengl::graphics::dimensions(int width, int height, float fov, float scale) {
    TRACE_SCOPE;

    if(width == 0 || height == 0) {
        return;
    }
    
    display_width = width;
    display_height = height;
    
    event(utilities::string() << "glViewport(" << display_width << "x" << display_height << ")");
    
    GL_TEST(glViewport(0, 0, display_width, display_height));

    ortho = spatial::matrix().ortho(0, display_width, 0, display_height);
    perspective = spatial::matrix().perspective(fov, (float)display_width / (float)display_height, 0.0f, 10.0f);

    // Setup the scene depth buffer
    {
        fbos[depth.instance].deinit();
        depth = spatial::quad(display_width, display_height);
        depth.texture.color = assets->reference<type::image>("depth");
        depth.texture.color->create(display_width, display_height, 0, 0, 0, 0);
        //depth.texture.depth = true;
        depth.xy_projection(0, 0, display_width, display_height, false, true);
        compile(depth);
        fbos[depth.instance].init(depth, this);
    }

    // Setup the render buffer
    {
        fbos[color.instance].deinit();
        release(color);
        color = spatial::quad(display_width, display_height);
        color.texture.color = assets->reference<type::image>("color");
        color.texture.color->create(display_width, display_height, 0, 0, 0, 0);
        color.xy_projection(0, 0, display_width, display_height, false, true);
        compile(color);
        fbos[color.instance].init(color, this);
    }

    // Setup the post process blur buffer
    {
        fbos[blur.instance].deinit();
        blur = spatial::quad(display_width * scale, display_height * scale);
        blur.texture.color = assets->reference<type::image>("blur");
        blur.texture.color->create(display_width * scale, display_height * scale, 0, 0, 0, 0);
        blur.xy_projection(0, 0, display_width * scale, display_height * scale, false, true);
        compile(blur);
        fbos[blur.instance].init(blur, this);
    }

    // Setup the picking buffer
    {
        fbos[picking.instance].deinit();
        picking = spatial::quad(display_width, display_height);
        picking.texture.color = assets->reference<type::image>("picking");
        picking.texture.color->create(display_width, display_height, 0, 0, 0, 0);
        picking.xy_projection(0, 0, display_width, display_height, false, true);
        compile(picking);
        // Picking reads back into its own buffer; `pixels` is reserved for
        // the back buffer so capture() always reflects the displayed frame.
        picking_pixels.resize(display_width * display_height * 4, 0);
        fbos[picking.instance].init(picking, this, false, picking_pixels.data());
    }
    
    // Setup the back buffer
    {
        fbos[back.instance].deinit();
        back = spatial::quad(display_width, display_height);
        back.texture.color = assets->reference<type::image>("back");
        back.texture.color->create(display_width, display_height, 0, 0, 0, 0);
        back.xy_projection(0, 0, display_width, display_height, false, true);
        compile(back);
        pixels.resize(display_width * display_height * 4, 0);
        fbos[back.instance].init(back, this, false, pixels.data());
    }
}

void implementation::opengl::graphics::init(void) {
    TRACE_SCOPE;

    // Depth test
    trace->debug() << "Enabling Depth Test...";
    GL_TEST(glEnable(GL_DEPTH_TEST));
    GL_TEST(glDepthFunc(GL_LEQUAL));
    GL_TEST(glDepthMask(GL_TRUE));
    GL_TEST(glClearDepthf(1.0f));
    GL_TEST(glDepthRangef(0.0f, 1.0f));

    // Alpha blending
    trace->debug() << "Enabling Alpha Blending...";
    GL_TEST(glEnable(GL_BLEND));
    GL_TEST(glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA));

    // Backface culling, makes GLES rendering of objects easier since they don't need to be drawn back to front
    trace->debug() << "Enabling Backface Culling...";
    GL_TEST(glEnable(GL_CULL_FACE));
    GL_TEST(glFrontFace(GL_CCW));
    GL_TEST(glCullFace(GL_BACK));

    auto glsl = glGetString(GL_SHADING_LANGUAGE_VERSION);

    trace->debug() << "Using GLSL Version: " << (glsl ? (const char*)glsl : "unknown");

    //auto str = utilities::tokenize((const char*)glGetString(GL_EXTENSIONS), " ");

    // Setup the ray used for drawing normals
    trace->debug() << "Creating Ray Primitive...";
    ray = spatial::ray(spatial::vector(0.0, 0.0, 0.0), spatial::vector(2.0, 0.0, 0.0));
    ray.texture.color = assets->reference<type::image>("ray");
    ray.texture.color->create(1, 1, 255, 255, 255, 255);
    ray.xy_projection(0, 0, 1, 1);
    compile(ray);

    // Setup the shadow depth map
    trace->debug() << "Creating Shadow Map Primitive...";
    shadow = spatial::quad(256, 256);
    trace->debug() << "Creating Shadow Map Texture...";
    shadow.texture.color = assets->reference<type::image>("shadowmap");
    trace->debug() << "Allocating Shadow Map Texture...";
    shadow.texture.color->create(4096, 4096, 0, 0, 0, 0);
    //shadow.texture.depth = true;
    trace->debug() << "Projecting Shadow Map Texture...";
    shadow.xy_projection(0, 0, shadow.texture.color->properties.width, shadow.texture.color->properties.height);
    trace->debug() << "Compiling Shadow Map Shader...";
    compile(shadow);

    // Calculate the offsets
    trace->debug() << "Calculating Structure Offsets...";
    spatial::vector vector({ 256.0f });
    unsigned char* vector_ptr = (unsigned char*)&vector;
    for (int i = 0; i < sizeof(spatial::vector); i++) {
        if (*(spatial::vector::type_t*)(vector_ptr + i) == 256.0f) {
            offset_vector = i;
            break;
        }
    }
    
    auto size_vertex = sizeof(spatial::vertex);
    auto size_vector = sizeof(spatial::vector);
    
    auto size_type = sizeof(spatial::vector::type_t);
    
    auto sum_type = size_type * 3;
    auto sum_vector = size_vector * 3;
    
    spatial::matrix matrix({ {256.0f} });
    unsigned char* matrix_ptr = (unsigned char*)&matrix;
    for (int i = 0; i < sizeof(spatial::matrix); i++) {
        if (*(spatial::matrix::type_t*)(matrix_ptr + i) == 256.0f) {
            offset_matrix = i;
            break;
        }
    }
}

void implementation::opengl::graphics::clear(void) {
    TRACE_SCOPE;

    GL_TEST(glClearColor(0.0f, 0.0f, 0.0f, 0.0f));
    GL_TEST(glClear(GL_DEPTH_BUFFER_BIT | GL_COLOR_BUFFER_BIT));
}

void implementation::opengl::graphics::flush(void) {
    TRACE_SCOPE;

    GL_TEST(glFlush());
}

bool implementation::opengl::graphics::compile(type::shader& shader) {
    TRACE_SCOPE;

    if (shader.compiled()) {
        return false;
    }

    if (shader.resource == NULL) {
        shader.resource = new type::info::opaque_t();
    }

    switch (shader.format()) {
    case(type::format::FORMAT_VERT):
        shader.resource->context = glCreateShader(GL_VERTEX_SHADER);
        break;
    case(type::format::FORMAT_FRAG):
        shader.resource->context = glCreateShader(GL_FRAGMENT_SHADER);
        break;
    }
    if (!shader.resource->context) {
        trace->error() << "Failed to create shader: " << shader.name;
        return false;
    }

    GLchar* text = (GLchar*)shader.text.c_str();
    GLint length = strlen(text);
    GL_TEST(glShaderSource(shader.resource->context, 1, (const GLchar**)&text, &length));

    GL_TEST(glCompileShader(shader.resource->context));
    
    GLint compiled = GL_FALSE;
    GL_TEST(glGetShaderiv(shader.resource->context, GL_COMPILE_STATUS, &compiled));
    if (compiled == GL_FALSE) {
        glGetShaderiv(shader.resource->context, GL_INFO_LOG_LENGTH, &length);
        if (length) {
            char* info = (char*)malloc(length);
            glGetShaderInfoLog(shader.resource->context, length, NULL, info);
            trace->error() << "Shader compile error: " << shader.name << ", " << info;
            event(info);
            free(info);
            glDeleteShader(shader.resource->context);
            shader.resource->context = 0;
            return false;
        }
    }

    return shader.compiled(true);
}

bool implementation::opengl::graphics::compile(type::program& program) {
    TRACE_SCOPE;

    if (program.compiled()) {
        return false;
    }

    if (compile(program.vertex) == false) {
        trace->error() << "Failed to compile vertex shader: " << program.vertex.name;
        return false;
    }
    if (compile(program.fragment) == false) {
        trace->error() << "Failed to compile fragment shader: " << program.fragment.name;
        return false;
    }

    if (program.resource == NULL) {
        program.resource = new type::info::opaque_t();
    }

    program.resource->context = glCreateProgram();
    if (!program.resource->context) {
        trace->error() << "Failed to create program: " << program.name;
        return false;
    }

    GL_TEST(glAttachShader(program.resource->context, program.vertex.resource->context));
    GL_TEST(glAttachShader(program.resource->context, program.fragment.resource->context));

    GL_TEST(glLinkProgram(program.resource->context));

    GLint linked = GL_FALSE;
    GL_TEST(glGetProgramiv(program.resource->context, GL_LINK_STATUS, &linked));
    if (linked != GL_TRUE) {
        GLint length = 0;
        glGetProgramiv(program.resource->context, GL_INFO_LOG_LENGTH, &length);
        if (length) {
            char* info = (char*)malloc(length);
            glGetProgramInfoLog(program.resource->context, length, NULL, info);
            trace->error() << "Program link error: " << info;
            event(info);
            free(info);
        }
        glDeleteProgram(program.resource->context);
        program.resource->context = 0;
    }

    GL_TEST(glUseProgram(program.resource->context));

    program.a_ModelMatrix = glGetAttribLocation(program.resource->context, "a_ModelMatrix");

    program.a_Identifier = glGetAttribLocation(program.resource->context, "a_Identifier");
    program.a_Flags = glGetAttribLocation(program.resource->context, "a_Flags");

    program.a_Vertex = glGetAttribLocation(program.resource->context, "a_Vertex");
    program.a_Texture = glGetAttribLocation(program.resource->context, "a_Texture");
    program.a_Normal = glGetAttribLocation(program.resource->context, "a_Normal");

    program.u_ProjectionMatrix = glGetUniformLocation(program.resource->context, "u_ProjectionMatrix");
    program.u_ViewMatrix = glGetUniformLocation(program.resource->context, "u_ViewMatrix");
    program.u_ModelMatrix = glGetUniformLocation(program.resource->context, "u_ModelMatrix");
    program.u_LightingMatrix = glGetUniformLocation(program.resource->context, "u_LightingMatrix");

    program.u_Clipping = glGetUniformLocation(program.resource->context, "u_Clipping");

    program.u_AmbientLightPosition = glGetUniformLocation(program.resource->context, "u_AmbientLightPosition");
    program.u_AmbientLightColor = glGetUniformLocation(program.resource->context, "u_AmbientLightColor");
    program.u_AmbientLightBias = glGetUniformLocation(program.resource->context, "u_AmbientLightBias");
    program.u_AmbientLightStrength = glGetUniformLocation(program.resource->context, "u_AmbientLightStrength");

    program.u_Flags = glGetUniformLocation(program.resource->context, "u_Flags");
    program.u_Parameters = glGetUniformLocation(program.resource->context, "u_Parameters");

    program.u_SurfaceTextureUnit = glGetUniformLocation(program.resource->context, "u_SurfaceTextureUnit");
    program.u_NormalTextureUnit = glGetUniformLocation(program.resource->context, "u_NormalTextureUnit");
    program.u_ShadowTextureUnit = glGetUniformLocation(program.resource->context, "u_ShadowTextureUnit");
    program.u_DepthTextureUnit = glGetUniformLocation(program.resource->context, "u_DepthTextureUnit");
    program.u_BlurTextureUnit = glGetUniformLocation(program.resource->context, "u_BlurTextureUnit");
    program.u_PickingTextureUnit = glGetUniformLocation(program.resource->context, "u_PickingTextureUnit");

    program.u_TextureSize = glGetUniformLocation(program.resource->context, "u_TextureSize");
    
    return program.compiled(true);
}

bool implementation::opengl::graphics::compile(type::material& material) {
    TRACE_SCOPE;

    if (material.compiled()) {
        return false;
    }
    if (material.color == NULL && material.normal == NULL) {
        trace->error() << "No color or normal texture provided for material: " << material.name;
        return false;
    }

    if (material.color) {
        if (material.color->resource == NULL) {
            material.color->resource = new type::info::opaque_t();
        }
        if (material.color->resource->context) {
            GL_TEST(glDeleteTextures(1, &material.color->resource->context));
        }
        if (material.depth) {
            GL_TEST(glGenTextures(1, &material.color->resource->context));
            GL_TEST(glBindTexture(GL_TEXTURE_2D, material.color->resource->context));
            GL_TEST(glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, material.color->properties.width, material.color->properties.height, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL));
            GL_TEST(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST));
            GL_TEST(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST));
            GL_TEST(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE));
            GL_TEST(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE));
        }
        else {
            GL_TEST(glGenTextures(1, &material.color->resource->context));
            GL_TEST(glBindTexture(GL_TEXTURE_2D, material.color->resource->context));
            GL_TEST(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR));
            GL_TEST(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR));
            // Clamp instead of the default GL_REPEAT: these color/blur textures are
            // non-power-of-two and sampled at fractional LODs, where repeat wrapping
            // on Apple's Metal-backed GL produced horizontal banding artifacts.
            GL_TEST(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE));
            GL_TEST(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE));
            GL_TEST(glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, material.color->properties.width, material.color->properties.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, material.color->raster.data()));
            GL_TEST(glGenerateMipmap(GL_TEXTURE_2D));
        }
    }

    if (material.normal) {
        if (material.normal->resource == NULL) {
            material.normal->resource = new type::info::opaque_t();
        }
        if (material.normal->resource->context) {
            GL_TEST(glDeleteTextures(1, &material.normal->resource->context));
        }
        GL_TEST(glGenTextures(1, &material.normal->resource->context));
        GL_TEST(glBindTexture(GL_TEXTURE_2D, material.normal->resource->context));
        GL_TEST(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR));
        GL_TEST(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR));
        GL_TEST(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE));
        GL_TEST(glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE));
        GL_TEST(glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, material.normal->properties.width, material.normal->properties.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, material.normal->raster.data()));
        GL_TEST(glGenerateMipmap(GL_TEXTURE_2D));
    }

    GL_TEST(glBindTexture(GL_TEXTURE_2D, 0));

    return material.compiled(true);
}

bool implementation::opengl::graphics::compile(type::object& object) {
    TRACE_SCOPE;

    for (auto &child : object.children) {
        compile(*child.get());
    }
    
    if (object.vertices.size() == 0) {
        trace->error() << "No vertices provided for object: " << object.name;
        return false;
    }
        
    compile(object.texture);
    
    type::program* shader = NULL;
    for(auto ptr=renderer.rbegin(); shader == NULL && ptr != renderer.rend(); ptr++) {
        shader = *ptr;
    }
    if(shader == NULL) {
        trace->error() << "No shader program available to compile object: " << object.name;
        return false;
    }
    compile(*shader);

    if (object.resource == NULL) {
        object.resource = new type::info::opaque_t();
    }
    
    if (object.resource->context != 0 && object.resource->vao.find(shader) != object.resource->vao.end()) {
        GL_TEST(glBindVertexArray(object.resource->vao[shader]));
        GL_TEST(glBindBuffer(GL_ARRAY_BUFFER, object.resource->context));
        GL_TEST(glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(spatial::vertex) * object.vertices.size(), object.vertices.data()));
    }
    else {
        GL_TEST(glGenVertexArrays(1, &object.resource->vao[shader]));
        GL_TEST(glBindVertexArray(object.resource->vao[shader]));

        GL_TEST(glGenBuffers(1, &object.resource->context));
        GL_TEST(glBindBuffer(GL_ARRAY_BUFFER, object.resource->context));
        GL_TEST(glBufferData(GL_ARRAY_BUFFER, sizeof(spatial::vertex) * object.vertices.size(), object.vertices.data(), GL_DYNAMIC_DRAW));
        
        if(shader->a_Vertex >= 0) GL_TEST(glVertexAttribPointer(shader->a_Vertex, 4, GL_FLOAT, GL_FALSE, sizeof(spatial::vertex), BUFFER_OFFSET(offset_vector)));
        if(shader->a_Texture >= 0) GL_TEST(glVertexAttribPointer(shader->a_Texture, 4, GL_FLOAT, GL_FALSE, sizeof(spatial::vertex), BUFFER_OFFSET(sizeof(spatial::vector) + offset_vector)));
        if(shader->a_Normal >= 0) GL_TEST(glVertexAttribPointer(shader->a_Normal, 4, GL_FLOAT, GL_TRUE, sizeof(spatial::vertex), BUFFER_OFFSET((sizeof(spatial::vector) * 2) + offset_vector)));

        if(shader->a_Vertex >= 0) GL_TEST(glEnableVertexAttribArray(shader->a_Vertex));
        if(shader->a_Texture >= 0) GL_TEST(glEnableVertexAttribArray(shader->a_Texture));
        if(shader->a_Normal >= 0) GL_TEST(glEnableVertexAttribArray(shader->a_Normal));
        
        object.compiled(true);
    }

    if(object.emitter) {
        if (object.emitter->id() == "objects/building.002") {
            int x = 0;
        }

        auto &entity = *object.emitter;

        if (entity.resource == NULL) {
            entity.resource = new type::info::opaque_t();
        }
        if (entity.identifiers.resource == NULL) {
            entity.identifiers.resource = new type::info::opaque_t();
        }
        if (entity.flags.resource == NULL) {
            entity.flags.resource = new type::info::opaque_t();
        }
        if (entity.positions.resource == NULL) {
            entity.positions.resource = new type::info::opaque_t();
        }

        if(entity.compile(reference)) {
            entity.resource->vao.clear();
        }
        
        if(entity.resource->vao.find(shader) != entity.resource->vao.end()) {
            // The instance count can grow after the buffers were first created
            // (e.g. new entities instantiated mid-game). Re-allocate any buffer
            // that is too small, otherwise glBufferSubData fails with
            // GL_INVALID_OPERATION and instance data never reaches the GPU.
            if(entity.identifiers.resource->context && entity.instances.size() > entity.identifiers.resource->allocated) {
                GL_TEST(glBindBuffer(GL_ARRAY_BUFFER, entity.identifiers.resource->context));
                GL_TEST(glBufferData(GL_ARRAY_BUFFER, sizeof(unsigned int) * entity.instances.size(), NULL, GL_DYNAMIC_DRAW));
                entity.identifiers.resource->allocated = entity.instances.size();
            }
            if(entity.flags.resource->context && entity.instances.size() > entity.flags.resource->allocated) {
                GL_TEST(glBindBuffer(GL_ARRAY_BUFFER, entity.flags.resource->context));
                GL_TEST(glBufferData(GL_ARRAY_BUFFER, sizeof(unsigned int) * entity.instances.size(), NULL, GL_DYNAMIC_DRAW));
                entity.flags.resource->allocated = entity.instances.size();
            }
            if(entity.positions.resource->context && entity.instances.size() > entity.positions.resource->allocated) {
                GL_TEST(glBindBuffer(GL_ARRAY_BUFFER, entity.positions.resource->context));
                GL_TEST(glBufferData(GL_ARRAY_BUFFER, sizeof(spatial::matrix) * entity.instances.size(), NULL, GL_DYNAMIC_DRAW));
                entity.positions.resource->allocated = entity.instances.size();
            }
            if(entity.identifiers.resource->context) {
                GL_TEST(glBindBuffer(GL_ARRAY_BUFFER, entity.identifiers.resource->context));
                GL_TEST(glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(unsigned int) * entity.instances.size(), entity.identifiers.content.data()));
                GL_TEST(glVertexAttribIPointer(shader->a_Identifier, 1, GL_UNSIGNED_INT, sizeof(unsigned int), BUFFER_OFFSET(0)));
                GL_TEST(glEnableVertexAttribArray(shader->a_Identifier));
                GL_TEST(glVertexAttribDivisor(shader->a_Identifier, 1));
            }
            
            if(entity.flags.resource->context) {
                GL_TEST(glBindBuffer(GL_ARRAY_BUFFER, entity.flags.resource->context));
                GL_TEST(glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(unsigned int) * entity.instances.size(), entity.flags.content.data()));
                GL_TEST(glVertexAttribIPointer(shader->a_Flags, 1, GL_UNSIGNED_INT, sizeof(unsigned int), BUFFER_OFFSET(0)));
                GL_TEST(glEnableVertexAttribArray(shader->a_Flags));
                GL_TEST(glVertexAttribDivisor(shader->a_Flags, 1));
            }
            
            if(entity.positions.resource->context) {
                GL_TEST(glBindBuffer(GL_ARRAY_BUFFER, entity.positions.resource->context));
                GL_TEST(glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(spatial::matrix) * entity.instances.size(), entity.positions.content.data()));
                GL_TEST(glVertexAttribPointer(shader->a_ModelMatrix + 0, 4, GL_FLOAT, GL_FALSE, sizeof(spatial::matrix), BUFFER_OFFSET(offset_matrix + sizeof(spatial::vector::type_t) * 0)));
                GL_TEST(glVertexAttribPointer(shader->a_ModelMatrix + 1, 4, GL_FLOAT, GL_FALSE, sizeof(spatial::matrix), BUFFER_OFFSET(offset_matrix + sizeof(spatial::vector::type_t) * 4)));
                GL_TEST(glVertexAttribPointer(shader->a_ModelMatrix + 2, 4, GL_FLOAT, GL_FALSE, sizeof(spatial::matrix), BUFFER_OFFSET(offset_matrix + sizeof(spatial::vector::type_t) * 8)));
                GL_TEST(glVertexAttribPointer(shader->a_ModelMatrix + 3, 4, GL_FLOAT, GL_FALSE, sizeof(spatial::matrix), BUFFER_OFFSET(offset_matrix + sizeof(spatial::vector::type_t) * 12)));

                GL_TEST(glEnableVertexAttribArray(shader->a_ModelMatrix + 0));
                GL_TEST(glEnableVertexAttribArray(shader->a_ModelMatrix + 1));
                GL_TEST(glEnableVertexAttribArray(shader->a_ModelMatrix + 2));
                GL_TEST(glEnableVertexAttribArray(shader->a_ModelMatrix + 3));

                GL_TEST(glVertexAttribDivisor(shader->a_ModelMatrix + 0, 1));
                GL_TEST(glVertexAttribDivisor(shader->a_ModelMatrix + 1, 1));
                GL_TEST(glVertexAttribDivisor(shader->a_ModelMatrix + 2, 1));
                GL_TEST(glVertexAttribDivisor(shader->a_ModelMatrix + 3, 1));
            }
        }
        else {
            if (entity.identifiers.resource->context) {
                GL_TEST(glDeleteBuffers(1, &entity.identifiers.resource->context));
                entity.identifiers.resource->context = 0;
            }
            if (shader->a_Identifier >= 0 && entity.identifiers.content.size()) {
                GL_TEST(glGenBuffers(1, &entity.identifiers.resource->context));
                GL_TEST(glBindBuffer(GL_ARRAY_BUFFER, entity.identifiers.resource->context));
                GL_TEST(glBufferData(GL_ARRAY_BUFFER, sizeof(unsigned int) * entity.instances.size(), NULL, GL_DYNAMIC_DRAW));
                entity.identifiers.resource->allocated = entity.instances.size();
                GL_TEST(glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(unsigned int) * entity.instances.size(), entity.identifiers.content.data()));
                GL_TEST(glVertexAttribIPointer(shader->a_Identifier, 1, GL_UNSIGNED_INT, 0, BUFFER_OFFSET(0)));
                GL_TEST(glEnableVertexAttribArray(shader->a_Identifier));
                GL_TEST(glVertexAttribDivisor(shader->a_Identifier, 1));
            }
            if (entity.flags.resource->context) {
                GL_TEST(glDeleteBuffers(1, &entity.flags.resource->context));
                entity.flags.resource->context = 0;
            }
            if (shader->a_Flags >= 0 && entity.flags.content.size()) {
                GL_TEST(glGenBuffers(1, &entity.flags.resource->context));
                GL_TEST(glBindBuffer(GL_ARRAY_BUFFER, entity.flags.resource->context));
                GL_TEST(glBufferData(GL_ARRAY_BUFFER, sizeof(unsigned int) * entity.instances.size(), NULL, GL_DYNAMIC_DRAW));
                entity.flags.resource->allocated = entity.instances.size();
                GL_TEST(glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(unsigned int) * entity.instances.size(), entity.flags.content.data()));
                GL_TEST(glVertexAttribIPointer(shader->a_Flags, 1, GL_UNSIGNED_INT, 0, BUFFER_OFFSET(0)));
                GL_TEST(glEnableVertexAttribArray(shader->a_Flags));
                GL_TEST(glVertexAttribDivisor(shader->a_Flags, 1));
            }
            if (entity.positions.resource->context) {
                GL_TEST(glDeleteBuffers(1, &entity.positions.resource->context));
                entity.positions.resource->context = 0;
            }
            if (shader->a_ModelMatrix >= 0 && entity.positions.content.size()) {
                GL_TEST(glGenBuffers(1, &entity.positions.resource->context));
                GL_TEST(glBindBuffer(GL_ARRAY_BUFFER, entity.positions.resource->context));
                GL_TEST(glBufferData(GL_ARRAY_BUFFER, sizeof(spatial::matrix) * entity.instances.size(), NULL, GL_DYNAMIC_DRAW));
                entity.positions.resource->allocated = entity.instances.size();
                GL_TEST(glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(spatial::matrix) * entity.instances.size(), entity.positions.content.data()));
                
                GL_TEST(glVertexAttribPointer(shader->a_ModelMatrix + 0, 4, GL_FLOAT, GL_FALSE, sizeof(spatial::matrix), BUFFER_OFFSET(offset_matrix + sizeof(spatial::vector::type_t) * 0)));
                GL_TEST(glVertexAttribPointer(shader->a_ModelMatrix + 1, 4, GL_FLOAT, GL_FALSE, sizeof(spatial::matrix), BUFFER_OFFSET(offset_matrix + sizeof(spatial::vector::type_t) * 4)));
                GL_TEST(glVertexAttribPointer(shader->a_ModelMatrix + 2, 4, GL_FLOAT, GL_FALSE, sizeof(spatial::matrix), BUFFER_OFFSET(offset_matrix + sizeof(spatial::vector::type_t) * 8)));
                GL_TEST(glVertexAttribPointer(shader->a_ModelMatrix + 3, 4, GL_FLOAT, GL_FALSE, sizeof(spatial::matrix), BUFFER_OFFSET(offset_matrix + sizeof(spatial::vector::type_t) * 12)));

                GL_TEST(glEnableVertexAttribArray(shader->a_ModelMatrix + 0));
                GL_TEST(glEnableVertexAttribArray(shader->a_ModelMatrix + 1));
                GL_TEST(glEnableVertexAttribArray(shader->a_ModelMatrix + 2));
                GL_TEST(glEnableVertexAttribArray(shader->a_ModelMatrix + 3));

                GL_TEST(glVertexAttribDivisor(shader->a_ModelMatrix + 0, 1));
                GL_TEST(glVertexAttribDivisor(shader->a_ModelMatrix + 1, 1));
                GL_TEST(glVertexAttribDivisor(shader->a_ModelMatrix + 2, 1));
                GL_TEST(glVertexAttribDivisor(shader->a_ModelMatrix + 3, 1));
            }
            
            entity.resource->vao[shader] = object.resource->vao[shader];
            entity.compiled(true); // okay to set this here... since each shader will recompile independently
        }
    }
        
    GL_TEST(glBindVertexArray(0));

    return true;
}

bool implementation::opengl::graphics::compile(type::font& font) {
    TRACE_SCOPE;

    if (font.compiled()) {
        return false;
    }

    for (auto& glyph : font.glyphs) {
        if (glyph.identifier) {
            compile(glyph.quad);
        }
    }

    return font.compiled(true);
}

bool implementation::opengl::graphics::compile(platform::assets* assets) {
    TRACE_SCOPE;

    for (auto program : assets->get<type::program>()) {
        compile(*program);
    }
    for (auto material : assets->get<type::material>()) {
        compile(*material);
    }
    for (auto object : assets->get<type::object>()) {
        compile(*object);
    }
    for (auto entity : assets->get<type::entity>()) {
        compile(*entity);
    }
    for (auto font : assets->get<type::font>()) {
        compile(*font);
    }
    return true;
}

void implementation::opengl::graphics::draw(type::object& object, type::program& shader, const spatial::matrix& projection, const spatial::matrix& view, const spatial::matrix& model, const spatial::matrix& lighting, unsigned int options) {
    TRACE_SCOPE;

    if (object.visible == false) {
        trace->debug() << "Object is not visible: " << object.name;
        return;
    }

    if (object.children.size()) {
        for (auto& child : object.children) {
            draw(*child.get(), shader, projection, view, model, lighting, options);
        }
    }

    if (object.vertices.size() == 0) {
        trace->debug() << "No vertices to draw for object: " << object.name;
        return;
    }

    //    static std::mutex lockgl;
    //    std::lock_guard<std::mutex> scoped(lockgl);

    //trace->debug() << "Drawing object: " << object.name << ", with shader: " << shader.name;

    renderer.push_back(&shader);
    compile(object);
    renderer.pop_back();
    
    if(object.resource->vao.find(&shader) != object.resource->vao.end()) {
        GL_TEST(glBindVertexArray(object.resource->vao[&shader]));
    }

    GL_TEST(glUseProgram(shader.resource->context));
    
    if (object.texture.color && object.texture.color->resource && object.texture.color->resource->context) {
        GL_TEST(glActiveTexture(GL_TEXTURE0));
        GL_TEST(glBindTexture(GL_TEXTURE_2D, object.texture.color->resource->context));
    }
    if (object.texture.normal && object.texture.normal->resource && object.texture.normal->resource->context) {
        GL_TEST(glActiveTexture(GL_TEXTURE0 + 1));
        GL_TEST(glBindTexture(GL_TEXTURE_2D, object.texture.normal->resource->context));
    }
    if (shadow.texture.color && shadow.texture.color->resource && shadow.texture.color->resource->context) {
        GL_TEST(glActiveTexture(GL_TEXTURE0 + 2));
        GL_TEST(glBindTexture(GL_TEXTURE_2D, shadow.texture.color->resource->context));
    }
    if (depth.texture.color && depth.texture.color->resource && depth.texture.color->resource->context) {
        GL_TEST(glActiveTexture(GL_TEXTURE0 + 3));
        GL_TEST(glBindTexture(GL_TEXTURE_2D, depth.texture.color->resource->context));
    }
    if (blur.texture.color && blur.texture.color->resource && blur.texture.color->resource->context) {
        GL_TEST(glActiveTexture(GL_TEXTURE0 + 4));
        GL_TEST(glBindTexture(GL_TEXTURE_2D, blur.texture.color->resource->context));
    }

    GL_TEST(glUniform1i(shader.u_SurfaceTextureUnit, 0));
    GL_TEST(glUniform1i(shader.u_NormalTextureUnit, 1));
    GL_TEST(glUniform1i(shader.u_ShadowTextureUnit, 2));
    GL_TEST(glUniform1i(shader.u_DepthTextureUnit, 3));
    GL_TEST(glUniform1i(shader.u_BlurTextureUnit, 4));

    if(object.texture.color) {
        GL_TEST(glUniform2f(shader.u_TextureSize, object.texture.color->properties.width, object.texture.color->properties.width));
    }
    
    GL_TEST(glUniformMatrix4fv(shader.u_ProjectionMatrix, 1, GL_FALSE, (GLfloat*)projection.data()));
    GL_TEST(glUniformMatrix4fv(shader.u_ViewMatrix, 1, GL_FALSE, (GLfloat*)view.data()));
    GL_TEST(glUniformMatrix4fv(shader.u_ModelMatrix, 1, GL_FALSE, (GLfloat*)model.data()));
    GL_TEST(glUniformMatrix4fv(shader.u_LightingMatrix, 1, GL_FALSE, (GLfloat*)lighting.data()));

    GL_TEST(glUniform4f(shader.u_AmbientLightPosition, ambient.position.eye.x, ambient.position.eye.y, ambient.position.eye.z, ambient.position.eye.w));
    GL_TEST(glUniform4f(shader.u_AmbientLightColor, ambient.color.x, ambient.color.y, ambient.color.z, ambient.color.w));
    GL_TEST(glUniform1f(shader.u_AmbientLightBias, ambient.bias));
    GL_TEST(glUniform1f(shader.u_AmbientLightStrength, ambient.strength));

    GL_TEST(glUniform4f(shader.u_Clipping, clip_top[clip_top.size()-1], clip_bottom[clip_bottom.size() - 1], clip_left[clip_left.size() - 1], clip_right[clip_right.size() - 1]));

    //GL_TEST(glUniform1ui(shader.u_Flags, object.flags));

    GL_TEST(glUniformMatrix4fv(shader.u_Parameters, 1, GL_FALSE, (GLfloat*)parameters.data()));
    
    // Draw either the solids or wireframes
    
    int instances = object.emitter ? object.emitter->size() : 1;
    if(instances == 0) {
        return;
    }
    //trace->debug() << "Drawing " << object.vertices.size() << " vertices of object: " << object.name << " with " << instances << " instances.";
    if (object.vertices.size() == 2 || options & render::WIREFRAME) {
        GL_TEST(glDrawArraysInstanced(GL_LINE_LOOP, 0, (int)object.vertices.size(), instances));
        frame.lines += object.vertices.size() / 2;
    }
    else {
        GL_TEST(glDrawArraysInstanced(GL_TRIANGLES, 0, (int)object.vertices.size(), instances));
        frame.triangles += object.vertices.size() / 3;
    }
    frame.vertices += object.vertices.size();

    GL_TEST(glBindVertexArray(0));
    GL_TEST(glUseProgram(0));
    
    // Primary object has been drawn, draw out the normals if requested.  Mostly for debugging.
    if (options & render::NORMALS) {
        for (auto vertex : object.vertices) {
            ray = spatial::ray(vertex.coordinate, vertex.normal + vertex.coordinate);
            compile(ray);
            draw(ray, shader, projection, view, model);
        }
    }
}

void implementation::opengl::graphics::draw(std::string text, type::font& font, type::program& shader, const spatial::matrix& projection, const spatial::matrix& view, const spatial::matrix& model, const spatial::matrix& lighting, unsigned int options) {
    TRACE_SCOPE;

    int prior = 0;
    spatial::matrix position = model;
    for (unsigned int i = 0; i < text.length(); i++) {
        position.translate(spatial::vector((float)font.kern(prior, text[i]), 0.0f, 0.0f));
        spatial::matrix relative = position;

        // Bounds check to prevent crash on missing glyphs (cast to unsigned char to avoid sign extension)
        unsigned char ch = static_cast<unsigned char>(text[i]);
        if (ch >= font.glyphs.size()) {
            continue; // Skip characters without glyphs
        }

        auto& glyph = font.glyphs[ch];

        relative.translate(spatial::vector((float)glyph.xoffset, (float)(font.point() - glyph.height - glyph.yoffset), 0.0f));

        draw(glyph.quad, shader, projection, view, relative);
        position.translate(spatial::vector((float)glyph.xadvance, 0.0f, 0.0f));
        prior = text[i];
    }
}


void implementation::opengl::graphics::ontarget(type::object& object) {
    if (fbos.find(object.instance) == fbos.end()) {
        if (fbos[object.instance].init(object, this, object.depth, object.pixels.size() ? object.pixels.data() : NULL) == false) {
            // No valid GL resource for this object's texture; leave the target
            // stack untouched so untarget() does not pop a frame we never pushed.
            fbos.erase(object.instance);
            return;
        }
    }
    fbos[object.instance].enable();
    target.push_back(&object);
}

void implementation::opengl::graphics::untarget() {
    if (target.size() == 0) {
        return;
    }
    fbos[target.back()->instance].disable();
    target.pop_back();
}

bool implementation::opengl::graphics::readback(type::object& object) {
    TRACE_SCOPE;

    if (object.texture.color == NULL) {
        return false;
    }
    // The raster may not have been uploaded to the GPU yet; do so now so the
    // framebuffer attachment exists and the readback below is valid.
    if (object.texture.color->resource == NULL || object.texture.color->resource->context == 0) {
        if (compile(object.texture) == false) {
            return false;
        }
    }

    int width = object.texture.color->properties.width;
    int height = object.texture.color->properties.height;
    if (width <= 0 || height <= 0) {
        return false;
    }

    // Fill the texture raster (the buffer compile(material) uploads), not
    // object.pixels (the FBO auto-collect scratch buffer).
    object.texture.color->raster.resize((size_t)width * height * 4, 0);

    auto existing = fbos.find(object.instance);
    bool created = false;
    if (existing == fbos.end() || existing->second.initialized(width, height) == false) {
        if (existing != fbos.end()) {
            existing->second.deinit();
        }
        fbos[object.instance].init(object, this, object.depth, NULL);
        created = true;
    }

    GL_TEST(glBindFramebuffer(GL_FRAMEBUFFER, fbos[object.instance].framebuffer()));
    GL_TEST(glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, object.texture.color->raster.data()));
    GL_TEST(glBindFramebuffer(GL_FRAMEBUFFER, defaultFramebuffer));

    // The texture was uploaded (blank) when the FBO was created; mark it dirty
    // so the next compile() re-uploads the read-back raster to the GPU.
    object.texture.compiled(false);

    if (created) {
        fbos[object.instance].deinit();
    }

    return true;
}

bool implementation::opengl::graphics::readback_window(std::vector<unsigned char>& dest) {
    TRACE_SCOPE;

    if (display_width <= 0 || display_height <= 0) {
        return false;
    }

    // Read framebuffer 0 - the window's default framebuffer, i.e. the frame
    // the compositor is about to present. glReadPixels rows are bottom-up; the
    // caller receives them in GL order (same convention as readback()).
    dest.resize((size_t)display_width * display_height * 4, 0);

    GL_TEST(glBindFramebuffer(GL_FRAMEBUFFER, defaultFramebuffer));

    // TEMP DIAGNOSTIC: query the actual bound framebuffer.
    {
        static std::mutex rw_mutex;
        std::lock_guard<std::mutex> scoped(rw_mutex);
        std::ofstream out("/tmp/demoscon-trace.log", std::ios::app);
        GLint bound_fbo = -1;
        GLint viewport[4] = {0, 0, 0, 0};
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &bound_fbo);
        glGetIntegerv(GL_VIEWPORT, viewport);
        out << "readback_window-diag: disp=" << display_width << "x" << display_height
            << " bound_fbo=" << bound_fbo << " viewport=" << viewport[2] << "x" << viewport[3]
            << " defaultFramebuffer=" << defaultFramebuffer << std::endl;
    }

    // Drain any errors left pending by earlier rendering calls so the check
    // below reflects only this glReadPixels (GL_TEST is a no-op when _DEBUG_
    // is not defined, so pending errors would otherwise be misattributed).
    while (glGetError() != GL_NO_ERROR) { }
    glFinish();
    GL_TEST(glReadPixels(0, 0, display_width, display_height, GL_RGBA, GL_UNSIGNED_BYTE, dest.data()));
    GLenum err = glGetError();
    if (err != GL_NO_ERROR) {
        GL_REPORT_ERROR("glReadPixels(default framebuffer)", glGetErrorString(err));
        {
            static std::mutex rw_mutex;
            std::lock_guard<std::mutex> scoped(rw_mutex);
            std::ofstream out("/tmp/demoscon-trace.log", std::ios::app);
            out << "readback_window-diag: READ FAILED err=" << glGetErrorString(err) << std::endl;
        }
        dest.clear();
        return false;
    }
    return true;
}

bool implementation::opengl::graphics::capture(const std::string& path) {
    TRACE_SCOPE;

    if (pixels.empty() || display_width == 0 || display_height == 0) {
        return false;
    }

    // The FBO collector stores rows bottom-up (glReadPixels origin); flip for the top-down PNG layout.
    size_t row = (size_t)display_width * 4;
    std::vector<unsigned char> flipped(pixels.size());
    for (unsigned y = 0; y < display_height; y++) {
        memcpy(&flipped[(size_t)y * row], &pixels[(size_t)(display_height - 1 - y) * row], row);
    }

    format::png image;
    image.properties.width = display_width;
    image.properties.height = display_height;
    image.properties.bpp = 4;
    image.properties.channels = 4;
    image.properties.depth = 8;
    image.raster.resize(flipped.size());
    memcpy(image.raster.data(), flipped.data(), flipped.size());

    return image.save(path);
}

void implementation::opengl::graphics::oninvert() {
    GL_TEST(glCullFace(GL_FRONT));
}

void implementation::opengl::graphics::uninvert() {
    GL_TEST(glCullFace(GL_BACK));
}

void implementation::opengl::graphics::release(type::object& o) {
    if (o.resource == NULL) {
        return;
    }
    for (auto vao : o.resource->vao) {
        glDeleteVertexArrays(1, &vao.second);
    }
    glDeleteBuffers(1, &o.resource->context);
    delete(o.resource);
    o.resource = NULL;
}

#endif
