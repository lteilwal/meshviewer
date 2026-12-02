/*
 * benchmark.h - cpu vs cuda vertex transform benchmark
 *
 * runs the same vertex transformation on the cpu loop and the cuda kernel for the loaded mesh and
 * for synthetic workloads, averages the timings, and returns them (the info window shows the table;
 * the same table is also printed to the console).
 */

#pragma once
#include <string>
#include <vector>

class Mesh;
struct rData;

// averaged timings for one workload (milliseconds per iteration)
struct BenchmarkRow {
	std::string label;
	int vertices = 0;
	float cpuMs = 0.0f;
	float gpuTotalMs = 0.0f;   // h2d + kernel + d2h
	float h2dMs = 0.0f;
	float kernelMs = 0.0f;
	float d2hMs = 0.0f;
	float kernelSpeedup = 0.0f;   // cpu / kernel
	float totalSpeedup = 0.0f;    // cpu / gpu total
};

struct BenchmarkReport {
	bool valid = false;        // false until a run has completed
	int iterations = 0;
	int viewportW = 0;
	int viewportH = 0;
	std::vector<BenchmarkRow> rows;
};

// run the cpu vs cuda benchmark suite on the loaded mesh and synthetic workload sizes.
// blocks until finished; also prints the results table to the console
BenchmarkReport runBenchmarkSuite(const Mesh& mesh, const rData& rd, int iterations = 50);
