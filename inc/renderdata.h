/*
 * renderdata.h - rendering context, camera and other metrics
 */

#pragma once
#include "enum.h"
#include "calc.h"

// rendering context and profiling data container
struct rData {
	// viewport dimensions in pixels (the 3d area, not the whole window). set by the gui layout every frame
	int w = 1280;
	int h = 720;

	// model transformation (never changed by the viewer: navigation only moves the camera) and camera state
	Transform modelTransform;
	Camera camera;

	// active compute mode for vertex transformations
	computeMode mode = computeMode::CPU;

	// automatic camera orbit around the object (rotate toggle; off by default, switched off by manual navigation)
	bool continuousRotation = false;

	// runtime profiler metrics
	float frameTimeMs = 0.0f;
	float fps = 0.0f;
	float updateTimeMs = 0.0f;
	float transformTimeMs = 0.0f;
	float drawTimeMs = 0.0f;
	float presentTimeMs = 0.0f;

	// cuda specific breakdown timings in milliseconds
	float gpuH2DMs = 0.0f;
	float gpuKernelMs = 0.0f;
	float gpuD2HMs = 0.0f;
	float gpuTotalMs = 0.0f;

	// set by the info window's benchmark button; the main loop runs the suite after the current frame
	bool runBenchmarkRequested = false;
};
