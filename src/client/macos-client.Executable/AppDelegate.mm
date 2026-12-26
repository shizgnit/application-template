#define _IMPORT
#import "AppDelegate.h"
#undef _IMPORT

#import "engine.hpp"
#import "application.hpp"

#include <fstream>
#include <string>

// Diagnostic tracing of the real-game window/drawable geometry. Enabled by
// the DEMOLITION_TRACE environment variable or a /tmp/demoscon-trace flag
// file (so it works with `open DemoCon.app`, which does not forward the
// environment). Appends to /tmp/demoscon-trace.log so a "smoke but no
// collapse" / "stale initial frame" report can be classified as a drawable
// size mismatch (rendering into a region of the window the user is not
// seeing) versus a genuine render-logic fault. Costs nothing when disabled.
static bool demoscon_trace_enabled() {
    static int enabled = -1;
    if (enabled == -1) {
        enabled = 0;
        if (getenv("DEMOLITION_TRACE") != NULL) {
            enabled = 1;
        }
        else {
            std::ifstream flag("/tmp/demoscon-trace");
            enabled = flag.good() ? 1 : 0;
        }
    }
    return enabled == 1;
}

static void demoscon_trace(const std::string& line) {
    if (demoscon_trace_enabled() == false) {
        return;
    }
    std::ofstream out("/tmp/demoscon-trace.log", std::ios::app);
    out << line << std::endl;
}

@interface AppDelegate ()
{
    application *instance;
}

@end

@implementation AppDelegate

- (void)applicationDidFinishLaunching:(NSNotification *)aNotification {
    // Create the engine application up front so the display-link draw loop
    // can never observe a nil instance; resize: reuses this instance and
    // only updates its dimensions.
    if (instance == nil) {
        NSScreen *mainScreen = [NSScreen mainScreen];
        NSRect frame = [mainScreen frame];
        CGFloat scale = mainScreen.backingScaleFactor;

        assets->init();
        assets->set("shader.path", std::string("shaders-apple"));
        assets->set("shader.version", std::string("#version 410 core"));

        instance = new app();
        instance->dimensions(frame.size.width, frame.size.height, scale);
        instance->on_startup();
        instance->started = true;

        // Report the geometry the engine was handed at launch. The window is
        // created from the full screen frame, so if the actual drawable ever
        // differs from this (a resized/moved window, a different screen, a
        // scaled display), the renderer keeps drawing into a region of the
        // window the user is not seeing - the "initial frame still visible"
        // symptom.
        {
            char buf[512];
            snprintf(buf, sizeof(buf),
                     "app-launch: told-engine=%.0fx%.0f scale=%.2f screen=%.0fx%.0f",
                     frame.size.width, frame.size.height, (double)scale,
                     frame.size.width, frame.size.height);
            demoscon_trace(std::string(buf));
        }
    }
}


- (void)applicationWillTerminate:(NSNotification *)aNotification {
    // Insert code here to tear down your application
}


- (BOOL)applicationSupportsSecureRestorableState:(NSApplication *)app {
    return YES;
}

- (void) resize:(NSRect *)rect {
    NSScreen * main = [NSScreen mainScreen];
    CGFloat scale = main.backingScaleFactor;

    // rect is the view's bounds converted to backing pixels by the caller
    // (View.m reshape). Log it alongside the engine's previous size so a
    // drawable/engine size mismatch - the renderer drawing into a region the
    // user is not seeing - is visible in the trace.
    {
        char buf[512];
        int prev_w = instance != NULL ? instance->getWidth() : -1;
        int prev_h = instance != NULL ? instance->getHeight() : -1;
        snprintf(buf, sizeof(buf),
                 "app-resize: drawable=%.0fx%.0f scale=%.2f prev-engine=%.0fx%.0f",
                 rect->size.width, rect->size.height, (double)scale,
                 (double)prev_w, (double)prev_h);
        demoscon_trace(std::string(buf));
    }

    if(instance == nil) {
        assets->init();
        assets->set("shader.path", std::string("shaders-apple"));
        assets->set("shader.version", std::string("#version 410 core"));
        
        instance = new app();
        instance->dimensions(rect->size.width, rect->size.height, scale);
        instance->on_startup();
        instance->started = true;
    }
    else {
        instance->dimensions(rect->size.width, rect->size.height, scale);
    }
}
- (void) draw {
    instance->on_interval();
    instance->on_draw();
}

- (void) keyDown:(NSEvent *)event {
    //unichar hid = [[event charactersIgnoringModifiers] characterAtIndex:0];
    int keyCode = event.keyCode;
    int key = platform::keys[keyCode].vkey;
    if(gui->raise({ platform::input::KEY, platform::input::DOWN, key, 0, 0.0f, { 0.0f, 0.0f, 0.0f } }, 0, 0) == false) {
        input->raise({ platform::input::KEY, platform::input::DOWN, key, 1, 0.0f, { 0.0f, 0.0f, 0.0f } });
    }
}
- (void) keyUp:(NSEvent *)event {
    //unichar hid = [[event charactersIgnoringModifiers] characterAtIndex:0];
    int keyCode = event.keyCode;
    int key = platform::keys[keyCode].vkey;
    if(gui->raise({ platform::input::KEY, platform::input::UP, key, 0, 0.0f, { 0.0f, 0.0f, 0.0f } }, 0, 0) == false) {
        input->raise({ platform::input::KEY, platform::input::UP, key, 1, 0.0f, { 0.0f, 0.0f, 0.0f } });
    }
}
- (void) mouseDown:(NSEvent *)event {
    NSPoint global = [NSEvent mouseLocation];
    NSPoint point = [event locationInWindow];
    point.y = (instance->getHeight() / instance->getScale()) - point.y;
   
    point.x = point.x * instance->getScale();
    point.y = point.y * instance->getScale();
    
    NSUInteger button = [NSEvent pressedMouseButtons];
    
    if(gui->raise({ platform::input::POINTER, platform::input::DOWN, 1, 0, 0.0f, { static_cast<float>(point.x), static_cast<float>(point.y), 0.0f } }, point.x, point.y) == false) {
        input->raise({ platform::input::POINTER, platform::input::DOWN, 1, 0, 0.0f, { static_cast<float>(point.x), static_cast<float>(point.y), 0.0f } });
    }
}
- (void) mouseMoved:(NSEvent *)event {
    NSPoint point = [event locationInWindow];
    point.y = (instance->getHeight() / instance->getScale()) - point.y;

    point.x = point.x * instance->getScale();
    point.y = point.y * instance->getScale();

    if(gui->raise({ platform::input::POINTER, platform::input::MOVE, 0, 0, 0.0f, { static_cast<float>(point.x), static_cast<float>(point.y), 0.0f } }, point.x, point.y) == false) {
        input->raise({ platform::input::POINTER, platform::input::MOVE, 0, 1, 0.0f, { static_cast<float>(point.x), static_cast<float>(point.y), 0.0f } });
    }
}
- (void) mouseDragged:(NSEvent *)event {
    NSPoint point = [event locationInWindow];
    point.y = (instance->getHeight() / instance->getScale()) - point.y;
   
    point.x = point.x * instance->getScale();
    point.y = point.y * instance->getScale();
   
    if(gui->raise({ platform::input::POINTER, platform::input::MOVE, 0, 0, 0.0f, { static_cast<float>(point.x), static_cast<float>(point.y), 0.0f } }, point.x, point.y) == false) {
        input->raise({ platform::input::POINTER, platform::input::MOVE, 0, 1, 0.0f, { static_cast<float>(point.x), static_cast<float>(point.y), 0.0f } });
    }
}
- (void) mouseUp:(NSEvent *)event {
    NSPoint point = [event locationInWindow];
    point.y = (instance->getHeight() / instance->getScale()) - point.y;
    
    point.x = point.x * instance->getScale();
    point.y = point.y * instance->getScale();
     
    if(gui->raise({ platform::input::POINTER, platform::input::UP, 1, 0, 0.0f, { static_cast<float>(point.x), static_cast<float>(point.y), 0.0f } }, point.x, point.y) == false) {
        input->raise({ platform::input::POINTER, platform::input::UP, 1, 0, 0.0f, { static_cast<float>(point.x), static_cast<float>(point.y), 0.0f } });
    }
}
- (void) scrollWheel:(NSEvent *)event {
    NSPoint point = [event locationInWindow];
    CGFloat travel = [event scrollingDeltaY];
    
    point.x = point.x * instance->getScale();
    point.y = point.y * instance->getScale();
   
    if(gui->raise({ platform::input::POINTER, platform::input::WHEEL, 0, 0, (float)travel, { static_cast<float>(point.x), static_cast<float>(point.y), 0.0f } }, point.x, point.y) == false) {
        input->raise({ platform::input::POINTER, platform::input::WHEEL, 0, 0, (float)travel, { static_cast<float>(point.x), static_cast<float>(point.y), 0.0f } });
    }
}

@end
