// win.cpp - application lifecycle, main loop timing, frame composition (toolbar -> viewport scene -> gui windows)

#include "win.h"
#include "mesh.h"
#include "input.h"
#include "fileprocessor.h"
#include "calc.h"
#include "render.h"
#include "benchmark.h"
#include "theme.h"
#include "viewport.h"
#include <SDL3/SDL.h>
#include <chrono>
#include <iostream>

// initialize sdl, window, renderer, gui, preferences and load mesh file
int SDLApp::launchWindow() {
	if (!SDL_Init(SDL_INIT_VIDEO)) {
		SDL_Log("Error initialising SDL: %s", SDL_GetError());
		return 1;
	}
	mwin = SDL_CreateWindow("MeshViewer", 1280, 720, SDL_WINDOW_RESIZABLE);
	if (mwin == nullptr) {
		SDL_Log("Error creating window: %s", SDL_GetError());
		SDL_Quit();
		return 1;
	}
	// room for the info and settings windows side by side (460 + 330 px plus margins)
	SDL_SetWindowMinimumSize(mwin, 900, 600);
	SDL_SetWindowPosition(mwin, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);

	mren = SDL_CreateRenderer(mwin, "opengl");
	if (mren == nullptr) {
		SDL_Log("Error creating renderer: %s", SDL_GetError());
		SDL_DestroyWindow(mwin);
		SDL_Quit();
		return 1;
	}

	if (!gui.init(mwin, mren)) {
		SDL_Log("Error initialising the gui");
		SDL_DestroyRenderer(mren);
		SDL_DestroyWindow(mwin);
		SDL_Quit();
		return 1;
	}

	// saved input bindings; defaults if there is no file
	bool prefsLoaded = loadPreferences(prefs);

	std::string fileName = "mesh.obj";
	loadFile(fileName, mesh);

	// display startup banner and control instructions in console
	std::cout << "MESHVIEWER\n";
	std::cout << "mesh loaded: " << mesh.verts.size() << " vertices, " << mesh.edges.size() << " unique edges, "
		<< mesh.faceCount << " faces\n";
	std::cout << "preferences: " << (prefsLoaded ? "loaded from " : "defaults (will be saved to ") << preferencesPath() << (prefsLoaded ? "" : ")") << "\n";
	auto in = [this](Action a) { return bindingName(prefs.get(a)); };
	std::cout << "controls (change them in Settings): orbit = hold " << in(Action::OrbitDrag) << " and drag | zoom = "
		<< in(Action::ZoomIn) << " / " << in(Action::ZoomOut) << " | orbit steps = " << in(Action::OrbitLeft) << ", "
		<< in(Action::OrbitRight) << ", " << in(Action::OrbitUp) << ", " << in(Action::OrbitDown) << " | reset view = "
		<< in(Action::ResetView) << "\n";
	std::cout << "toolbar: Rotate (automatic camera orbit), Compute (CPU/CUDA), Info (mesh, profiler, benchmark), Settings\n";

	runTick();

	// shutdown: save preferences, then release gui and sdl objects
	savePreferences(prefs);
	gui.shutdown();
	SDL_DestroyRenderer(mren);
	SDL_DestroyWindow(mwin);
	SDL_Quit();
	return 0;
}

// main application loop with frame timing and profiler dispatch
void SDLApp::runTick() {
	mrunning = true;
	while (mrunning) {
		// record start of frame timestamp
		auto frameStart = std::chrono::high_resolution_clock::now();

		Input();
		Update();
		Render();

		// record end of frame timestamp and calculate frame time
		auto frameEnd = std::chrono::high_resolution_clock::now();
		renData.frameTimeMs = std::chrono::duration<float, std::milli>(frameEnd - frameStart).count();
		if (renData.frameTimeMs > 0.0f) {
			renData.fps = 1000.0f / renData.frameTimeMs;
		}
		frameCount++;

		// write preferences when a binding was changed
		if (gui.takePreferencesChanged()) {
			savePreferences(prefs);
		}

		// run the benchmark requested from the info window. the frame just presented shows "Running...";
		// the window pauses until the suite finishes, then the next frame shows the results
		if (renData.runBenchmarkRequested) {
			benchmarkReport = runBenchmarkSuite(mesh, renData, 50);
			renData.runBenchmarkRequested = false;
		}
	}
}

InputContext SDLApp::makeInputContext() {
	InputContext ctx{ renData, prefs, mesh, inputState };
	ctx.viewport = viewport;
	ctx.uiWantsMouse = gui.wantsMouse();
	ctx.uiWantsKeyboard = gui.wantsKeyboard();
	return ctx;
}

// poll and process input events
void SDLApp::Input() {
	while (SDL_PollEvent(&event)) {
		// the gui sees every event first (hover, clicks, text focus)
		gui.processEvent(event);

		// while settings waits for a new input, nothing else reacts (except closing the window)
		if (gui.isCapturing() && event.type != SDL_EVENT_QUIT) {
			gui.captureEvent(event, prefs);
			continue;
		}

		InputContext ctx = makeInputContext();
		inputEvent(event, mrunning, ctx);
	}
}

// advance the automatic camera orbit (the model itself never moves)
void SDLApp::Update() {
	auto updateStart = std::chrono::high_resolution_clock::now();
	float dt = (renData.frameTimeMs > 0.0f) ? (renData.frameTimeMs / 1000.0f) : (1.0f / 60.0f);

	updateAutoOrbit(renData, dt);

	auto updateEnd = std::chrono::high_resolution_clock::now();
	renData.updateTimeMs = std::chrono::duration<float, std::milli>(updateEnd - updateStart).count();
}

// lay out the gui, draw the 3d viewport, draw the gui windows, and measure stage timings
void SDLApp::Render() {
	// clear the whole window (panels draw their own backgrounds on top)
	SDL_SetRenderViewport(mren, nullptr);
	SDL_SetRenderClipRect(mren, nullptr);
	SDL_SetRenderDrawColor(mren, theme::bg0Hard.r, theme::bg0Hard.g, theme::bg0Hard.b, 255);
	SDL_RenderClear(mren);

	// build the gui; the area below the toolbar is the 3d viewport (info/settings float on top of it)
	viewport = gui.build(renData, prefs, mesh, benchmarkReport);
	renData.w = (int)viewport.w;
	renData.h = (int)viewport.h;

	// frame the model once on the first frame, when the viewport size is known (later resets come from numpad .)
	if (needInitialReset) {
		renData.camera.resetView(mesh.boundRadius, (float)renData.w / (float)renData.h);
		needInitialReset = false;
	}

	// draw the scene into the viewport rectangle only
	SDL_Rect vr = { (int)viewport.x, (int)viewport.y, renData.w, renData.h };
	SDL_Rect clip = { 0, 0, renData.w, renData.h };   // clip rectangle is relative to the viewport
	SDL_SetRenderViewport(mren, &vr);
	SDL_SetRenderClipRect(mren, &clip);

	// world axes (always shown) first so the model draws over them
	drawAxes(mren, renData.camera, mesh.boundRadius, renData.w, renData.h);

	// transform mesh vertices using active compute mode
	std::vector<Point2D> screenPoints;
	SceneXform xform;
	transformMeshVertices(mesh, screenPoints, renData, xform);

	// measure draw time for wireframe points and lines
	auto drawStart = std::chrono::high_resolution_clock::now();
	SDL_SetRenderDrawColor(mren, theme::yellow.r, theme::yellow.g, theme::yellow.b, 255);
	renderMeshPoints(mren, screenPoints);
	SDL_SetRenderDrawColor(mren, theme::fg.r, theme::fg.g, theme::fg.b, 255);
	renderMeshEdges(mren, mesh, screenPoints, xform, renData.w, renData.h);
	auto drawEnd = std::chrono::high_resolution_clock::now();
	renData.drawTimeMs = std::chrono::duration<float, std::milli>(drawEnd - drawStart).count();

	// back to the full window for the gui
	SDL_SetRenderViewport(mren, nullptr);
	SDL_SetRenderClipRect(mren, nullptr);
	gui.render(mren);

	// measure present time
	auto presentStart = std::chrono::high_resolution_clock::now();
	SDL_RenderPresent(mren);
	auto presentEnd = std::chrono::high_resolution_clock::now();
	renData.presentTimeMs = std::chrono::duration<float, std::milli>(presentEnd - presentStart).count();
}
