/*
 * input.h - camera navigation from sdl input events
 *
 * what this file does:
 * 1. mouse orbit: drag while holding the bound mouse button (middle by default)
 * 2. orbit steps (default numpad 4 / 6 horizontal, 8 / 2 vertical), zoom (default wheel) and reset view
 *    (default numpad .), each triggered by the key or wheel direction bound to it in Preferences
 * 3. automatic camera orbit (rotate toggle) and stopping it when the user takes over
 *
 * the camera always orbits the world origin; nothing here moves the model or the orbit centre.
 * knows nothing about imgui (the gui tells it, through InputContext, when it owns the mouse or keyboard).
 */

#pragma once
#include <SDL3/SDL.h>
#include "mesh.h"
#include "renderdata.h"
#include "settings.h"
#include "viewport.h"

// fixed navigation values (no user settings for these)
constexpr float kOrbitDegPerPixel = 0.4f;     // mouse orbit: degrees per pixel of drag
constexpr float kStepOrbitDeg = 15.0f;        // orbit left/right/up/down step
constexpr float kZoomStep = 0.1f;             // fraction of the distance per zoom step (wheel notch or key press)
constexpr float kAutoOrbitDegPerSec = 30.0f;  // automatic camera orbit speed

// mouse orbit in progress
struct InputState {
	bool orbiting = false;
	int dragButton = 0;   // button that started the orbit
};

// everything the input handler needs for one event
struct InputContext {
	rData& rd;
	const Preferences& prefs;
	const Mesh& mesh;
	InputState& state;
	ViewportRect viewport;        // viewport rectangle in window coordinates
	bool uiWantsMouse = false;    // a gui window is under / using the pointer
	bool uiWantsKeyboard = false; // a gui widget is using the keyboard
};

// process one sdl event (sets running = false on quit)
void inputEvent(const SDL_Event& event, bool& running, InputContext& ctx);

// advance the automatic camera orbit (does nothing while the rotate toggle is off)
void updateAutoOrbit(rData& rd, float dtSeconds);
