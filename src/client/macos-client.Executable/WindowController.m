#import "WindowController.h"
#import "Window.h"
#import "AppDelegate.h"

@interface WindowController ()
{
    // Fullscreen window
    Window *_fullscreenWindow;

    // Non-Fullscreen window (also the initial window)
    NSWindow* _standardWindow;
}
@end

@implementation WindowController

- (instancetype)initWithWindow:(NSWindow *)window
{
    self = [super initWithWindow:window];

	if (self)
	{
		// Initialize to nil since it indicates app is not fullscreen
		_fullscreenWindow = nil;
    }
    
	return self;
}

- (void) goFullscreen
{
	// If app is already fullscreen...
	if(_fullscreenWindow)
	{
		//...don't do anything
		return;
	}

	// Remember the windowed window so goWindow can restore it
	_standardWindow = [self window];

	// Allocate a new fullscreen window
	_fullscreenWindow = [[Window alloc] init];

	// Resize the view to screensize
	NSRect viewRect = [_fullscreenWindow frame];

	// Set the view to the size of the fullscreen window
	[self.window.contentView setFrameSize: viewRect.size];

	// Set the view in the fullscreen window
	[_fullscreenWindow setContentView:self.window.contentView];

	// Hide non-fullscreen window so it doesn't show up when switching out
	// of this app (i.e. with CMD-TAB)
	[_standardWindow orderOut:self];
    
	// Set controller to the fullscreen window so that all input will go to
	// this controller (self)
	[self setWindow:_fullscreenWindow];

	// Show the window and make it the key window for input
	[_fullscreenWindow makeKeyAndOrderFront:self];
}

- (void) goWindow
{
	// If controller doesn't have a full screen window...
	if(_fullscreenWindow == nil)
	{
		//...app is already windowed so don't do anything
		return;
	}

	// The GL view currently lives in the fullscreen window; keep a
	// reference to it before anything is torn down
	NSView *glView = _fullscreenWindow.contentView;

	// Set controller to the standard window so that all input will go to
	// this controller (self)
	[self setWindow:_standardWindow];

	// Move the GL view back into the standard window. setContentView:
	// resizes the view to the window's content rect, which -reshape then
	// converts to pixels for the renderer.
	[_standardWindow setContentView:glView];

	// Show the window and make it the key window for input
	[_standardWindow makeKeyAndOrderFront:self];

	// Close the fullscreen window so it stops covering the screen and is
	// released. Without this it stays ordered front at menu-bar level.
	[_fullscreenWindow close];

	// Ensure we clear the fullscreen markers so our checks for
	// windowed vs. fullscreen mode elsewhere are correct, and the next
	// goFullscreen picks up the (restored) standard window again
	_fullscreenWindow = nil;
	_standardWindow = nil;
}


- (void) keyDown:(NSEvent *)event
{
	unichar c = [[event charactersIgnoringModifiers] characterAtIndex:0];

	switch (c)
	{
		// Handle [ESC] key
		case 27:
			if(_fullscreenWindow != nil)
			{
				[self goWindow];
			}
			return;
		// Have f key toggle fullscreen
		case 'f':
			if(_fullscreenWindow == nil)
			{
				[self goFullscreen];
			}
			else
			{
				[self goWindow];
			}
			return;
	}

	// Allow other character to be handled (or not and beep)
	//[super keyDown:event];
}

@end
