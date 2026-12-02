/*
 * gui.h - dear imgui interface: toolbar, info window, settings window
 *
 * what this file does:
 * 1. owns the imgui context (sdl3 + sdl renderer backends) and the gruvbox dark hard theme
 * 2. draws the toolbar (rotate, cpu/cuda, info, settings) and returns the rectangle below it as the
 *    3d viewport
 * 3. draws two small floating windows over the viewport's top-left corner:
 *    info (mesh information, profiler, benchmark) and settings (the input of each camera operation)
 * 4. captures the next key, wheel direction or mouse button when the user changes an input
 *
 * the gui only edits rData flags and Preferences; it contains no rendering or camera maths.
 */

#pragma once
#include <SDL3/SDL.h>
#include "benchmark.h"
#include "mesh.h"
#include "renderdata.h"
#include "settings.h"
#include "viewport.h"

class Gui {
public:
	// create the imgui context and backends. returns false on failure
	bool init(SDL_Window* window, SDL_Renderer* renderer);
	void shutdown();

	// feed every sdl event here first
	void processEvent(const SDL_Event& event);

	// did imgui want the pointer / keyboard during the previous frame
	bool wantsMouse() const;
	bool wantsKeyboard() const;

	// start a gui frame, build the toolbar and any open windows, and return the viewport rectangle
	// (window coordinates). benchmark = results of the last run (shown in the info window)
	ViewportRect build(rData& rd, Preferences& prefs, const Mesh& mesh, const BenchmarkReport& benchmark);

	// draw the gui (call after the 3d scene, with the sdl render viewport and clip rect reset)
	void render(SDL_Renderer* renderer);

	// input capture: while active, the app routes events here instead of to the viewport
	bool isCapturing() const { return captureAction_ >= 0; }
	void captureEvent(const SDL_Event& event, Preferences& prefs);

	// true once after a binding changed (the app then saves the preferences file)
	bool takePreferencesChanged();

private:
	void drawToolbar(rData& rd, float width, float height);
	void drawInfo(rData& rd, const Mesh& mesh, const BenchmarkReport& benchmark, float x, float y, float maxHeight);
	void drawSettings(Preferences& prefs, float x, float y);

	bool showInfo_ = false;
	bool showSettings_ = false;
	int captureAction_ = -1;   // index of the action waiting for a new input, -1 when not capturing
	bool prefsChanged_ = false;
	bool initialised_ = false;
};
