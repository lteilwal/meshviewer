/*
 * viewport.h - viewport rectangle and world axes
 *
 * what this file does:
 * 1. defines the rectangle of the window that holds the 3d scene (the gui lays it out)
 * 2. draws the world x/y/z axes (red/green/blue, positive half bright, negative half dim)
 *
 * all coordinates here are viewport-local pixels (origin at the viewport's top-left corner);
 * the caller sets the sdl render viewport to the rectangle before calling the draw functions.
 * knows nothing about imgui.
 */

#pragma once
#include <SDL3/SDL.h>
#include "calc.h"

struct ViewportRect {
	float x = 0.0f;
	float y = 0.0f;
	float w = 1.0f;
	float h = 1.0f;

	bool contains(float px, float py) const {
		return px >= x && py >= y && px < x + w && py < y + h;
	}
};

// draw the world axes through the origin. positive halves are bright, negative halves dim.
// w/h = viewport pixel size.
void drawAxes(SDL_Renderer* ren, const Camera& camera, float boundRadius, int w, int h);
