// viewport.cpp - world axes

#include "viewport.h"
#include "theme.h"
#include <algorithm>
#include <cmath>

namespace {

struct Color {
	float r, g, b;
};

// axis colours (red x, green y, blue z)
const Color kAxisColor[3] = {
	{ 255.0f, 51.0f, 82.0f },   // x red
	{ 139.0f, 220.0f, 0.0f },   // y green
	{ 40.0f, 144.0f, 255.0f },  // z blue
};

// dim version of a colour for the negative axis halves, blended toward the viewport background
Color dimmed(const Color& c) {
	const Color bg = { (float)theme::bg0Hard.r, (float)theme::bg0Hard.g, (float)theme::bg0Hard.b };
	const float k = 0.42f;
	return { c.r * k + bg.r * (1.0f - k), c.g * k + bg.g * (1.0f - k), c.b * k + bg.b * (1.0f - k) };
}

void setColor(SDL_Renderer* ren, const Color& c, unsigned char a = 255) {
	SDL_SetRenderDrawColor(ren, (Uint8)c.r, (Uint8)c.g, (Uint8)c.b, a);
}

// two-pixel-wide line so the axes stand out from the one-pixel wireframe
void drawThickLine(SDL_Renderer* ren, const Point2D& a, const Point2D& b) {
	SDL_RenderLine(ren, a.x, a.y, b.x, b.y);
	bool mostlyHorizontal = std::fabs(b.x - a.x) >= std::fabs(b.y - a.y);
	if (mostlyHorizontal) {
		SDL_RenderLine(ren, a.x, a.y + 1.0f, b.x, b.y + 1.0f);
	}
	else {
		SDL_RenderLine(ren, a.x + 1.0f, a.y, b.x + 1.0f, b.y);
	}
}

} // namespace

void drawAxes(SDL_Renderer* ren, const Camera& camera, float boundRadius, int w, int h) {
	float aspect = (float)w / (float)std::max(h, 1);
	float nearW = 0.1f;
	Mat4 viewProj = computeViewProj(camera, aspect, boundRadius, &nearW);

	// long enough to run well past the model. parts behind the camera are cut at the near plane and the
	// rest is clipped to the viewport, so the drawn direction is the true projection of the world axis
	float length = 20.0f * ((boundRadius > 0.0f) ? boundRadius : 1.0f);
	const Point3D origin(0.0f, 0.0f, 0.0f);

	for (int axis = 0; axis < 3; axis++) {
		Point3D pos(axis == 0 ? length : 0.0f, axis == 1 ? length : 0.0f, axis == 2 ? length : 0.0f);
		Point3D neg(-pos.x, -pos.y, -pos.z);
		Point2D a, b;

		// negative half first so the bright half is drawn on top at the origin
		setColor(ren, dimmed(kAxisColor[axis]));
		if (clipSegmentToScreen(viewProj, origin, neg, nearW, w, h, a, b)) {
			drawThickLine(ren, a, b);
		}
		setColor(ren, kAxisColor[axis]);
		if (clipSegmentToScreen(viewProj, origin, pos, nearW, w, h, a, b)) {
			drawThickLine(ren, a, b);
		}
	}
}
