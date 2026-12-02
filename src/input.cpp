// input.cpp - camera navigation through the configurable bindings: mouse orbit, orbit steps, zoom, reset, automatic orbit

#include "input.h"
#include <algorithm>
#include <cmath>

// any manual camera input hands control back to the user: the automatic orbit is switched off
// and stays off until the rotate toggle is pressed again
static void takeManualControl(rData& rd) {
	rd.continuousRotation = false;
}

// perform one key/wheel action. amount = number of steps (1 for a key press, notches for the wheel)
static void runAction(Action action, float amount, InputContext& ctx) {
	rData& rd = ctx.rd;
	Camera& cam = rd.camera;
	float minD = minZoomDistance(ctx.mesh.boundRadius);
	float maxD = maxZoomDistance(ctx.mesh.boundRadius);
	switch (action) {
	// one step changes the distance by kZoomStep; fractional (high-resolution) wheel notches scale it
	case Action::ZoomIn:  takeManualControl(rd); cam.zoom(std::pow(1.0f - kZoomStep, amount), minD, maxD); break;
	case Action::ZoomOut: takeManualControl(rd); cam.zoom(std::pow(1.0f - kZoomStep, -amount), minD, maxD); break;
	// horizontal orbit (azimuth about the vertical axis); "left" moves the camera to its left
	case Action::OrbitLeft:  takeManualControl(rd); cam.orbit(-kStepOrbitDeg * amount, 0.0f); break;
	case Action::OrbitRight: takeManualControl(rd); cam.orbit(+kStepOrbitDeg * amount, 0.0f); break;
	// vertical orbit (elevation); clamped near the poles by Camera::orbit
	case Action::OrbitUp:   takeManualControl(rd); cam.orbit(0.0f, +kStepOrbitDeg * amount); break;
	case Action::OrbitDown: takeManualControl(rd); cam.orbit(0.0f, -kStepOrbitDeg * amount); break;
	case Action::ResetView:
		takeManualControl(rd);
		cam.resetView(ctx.mesh.boundRadius, (float)rd.w / (float)std::max(rd.h, 1));
		break;
	default:
		break;   // OrbitDrag is a mouse drag, handled by the button / motion events
	}
}

void inputEvent(const SDL_Event& event, bool& running, InputContext& ctx) {
	rData& rd = ctx.rd;
	Camera& cam = rd.camera;

	switch (event.type) {
	case SDL_EVENT_QUIT:
		running = false;
		break;

	case SDL_EVENT_MOUSE_BUTTON_DOWN:
		// only the button bound to orbit, only inside the viewport, and never when a gui window is under the pointer
		if (ctx.prefs.get(Action::OrbitDrag) == Binding{ BindKind::Mouse, (int)event.button.button } && !ctx.uiWantsMouse &&
			ctx.viewport.contains(event.button.x, event.button.y)) {
			ctx.state.orbiting = true;
			ctx.state.dragButton = event.button.button;
		}
		break;

	case SDL_EVENT_MOUSE_BUTTON_UP:
		if (ctx.state.orbiting && event.button.button == ctx.state.dragButton) {
			ctx.state.orbiting = false;
			ctx.state.dragButton = 0;
		}
		break;

	case SDL_EVENT_MOUSE_MOTION:
		if (ctx.state.orbiting) {
			takeManualControl(rd);
			// dragging right turns the scene right (yaw decreases); dragging down raises the camera (pitch increases)
			cam.orbit(-event.motion.xrel * kOrbitDegPerPixel, event.motion.yrel * kOrbitDegPerPixel);
		}
		break;

	case SDL_EVENT_MOUSE_WHEEL: {
		if (ctx.uiWantsMouse || !ctx.viewport.contains(event.wheel.mouse_x, event.wheel.mouse_y) || event.wheel.y == 0.0f) {
			break;
		}
		// the direction picks the binding (wheel up / wheel down); the size is the number of notches
		Action action;
		if (findAction(ctx.prefs, Binding{ BindKind::Wheel, event.wheel.y > 0.0f ? 1 : -1 }, action)) {
			float notches = std::min(5.0f, std::fabs(event.wheel.y));
			runAction(action, action == Action::ResetView ? 1.0f : notches, ctx);
		}
		break;
	}

	case SDL_EVENT_KEY_DOWN: {
		if (ctx.uiWantsKeyboard) {
			break;
		}
		Action action;
		if (findAction(ctx.prefs, Binding{ BindKind::Key, (int)event.key.scancode }, action)) {
			// holding a key repeats steps; reset happens once per press
			if (event.key.repeat && action == Action::ResetView) {
				break;
			}
			runAction(action, 1.0f, ctx);
		}
		break;
	}

	default:
		break;
	}
}

void updateAutoOrbit(rData& rd, float dtSeconds) {
	if (rd.continuousRotation) {
		rd.camera.orbit(kAutoOrbitDegPerSec * dtSeconds, 0.0f);
	}
}
