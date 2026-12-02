// benchmark.cpp - cpu vs cuda vertex transform benchmark (results returned and printed to the console)

#include "benchmark.h"
#include "calc.h"
#include "mesh.h"
#include "renderdata.h"
#include "kernelCalc.h"
#include <cmath>
#include <iomanip>
#include <iostream>
#include <string>

// benchmark helper function for a specific vertex list
static BenchmarkRow benchmarkWorkload(const std::string& label, const std::vector<Point3D>& verts, const Mat4& mvp, int w, int h, float nearW, int iterations) {
	std::vector<Point2D> cpuOut;
	std::vector<Point2D> gpuOut;

	// warm-up iterations
	for (int i = 0; i < 5; i++) {
		transformVerticesCPU(verts, cpuOut, mvp, w, h, nearW);
		kernelLaunchCalc(verts, gpuOut, mvp, w, h, nearW, nullptr);
	}

	float totalCpuMs = 0.0f;
	float totalH2DMs = 0.0f;
	float totalKernelMs = 0.0f;
	float totalD2HMs = 0.0f;

	// run timed benchmark iterations
	for (int i = 0; i < iterations; i++) {
		totalCpuMs += transformVerticesCPU(verts, cpuOut, mvp, w, h, nearW);

		GpuTimings timings;
		kernelLaunchCalc(verts, gpuOut, mvp, w, h, nearW, &timings);
		totalH2DMs += timings.h2dMs;
		totalKernelMs += timings.kernelMs;
		totalD2HMs += timings.d2hMs;
	}

	// calculate average timings per iteration
	float avgCpu = totalCpuMs / (float)iterations;
	float avgH2D = totalH2DMs / (float)iterations;
	float avgKernel = totalKernelMs / (float)iterations;
	float avgD2H = totalD2HMs / (float)iterations;
	float avgGpuTotal = avgH2D + avgKernel + avgD2H;

	// calculate speedup ratios
	float totalSpeedup = (avgGpuTotal > 0.0f) ? (avgCpu / avgGpuTotal) : 0.0f;
	float kernelSpeedup = (avgKernel > 0.0f) ? (avgCpu / avgKernel) : 0.0f;

	BenchmarkRow row;
	row.label = label;
	row.vertices = (int)verts.size();
	row.cpuMs = avgCpu;
	row.gpuTotalMs = avgGpuTotal;
	row.h2dMs = avgH2D;
	row.kernelMs = avgKernel;
	row.d2hMs = avgD2H;
	row.kernelSpeedup = kernelSpeedup;
	row.totalSpeedup = totalSpeedup;

	// print row of benchmark results
	std::cout << std::left << std::setw(20) << label
		<< std::right << std::setw(10) << verts.size()
		<< std::setw(15) << std::fixed << std::setprecision(3) << avgCpu
		<< std::setw(18) << std::fixed << std::setprecision(3) << avgGpuTotal
		<< std::setw(13) << std::fixed << std::setprecision(3) << avgH2D
		<< std::setw(15) << std::fixed << std::setprecision(3) << avgKernel
		<< std::setw(13) << std::fixed << std::setprecision(3) << avgD2H
		<< std::setw(17) << std::fixed << std::setprecision(2) << kernelSpeedup << "x"
		<< std::setw(16) << std::fixed << std::setprecision(2) << totalSpeedup << "x"
		<< "\n";
	return row;
}

// execute full benchmark suite on loaded mesh and scaled workloads
BenchmarkReport runBenchmarkSuite(const Mesh& mesh, const rData& rd, int iterations) {
	BenchmarkReport report;
	report.iterations = iterations;
	report.viewportW = rd.w;
	report.viewportH = rd.h;

	// calculate current model view projection matrix (same builder the renderer uses)
	float aspect = (float)rd.w / (float)((rd.h > 0) ? rd.h : 1);
	float nearW = 0.1f;
	Mat4 mvp = computeMVP(rd.modelTransform, rd.camera, aspect, mesh.boundRadius, &nearW);

	std::cout << "                             CPU vs CUDA BENCHMARK & PERFORMANCE PROFILE                                \n";
	std::cout << "iterations per test: " << iterations << " | viewport size: " << rd.w << "x" << rd.h << "\n";
	std::cout << "loaded mesh vertex count: " << mesh.verts.size() << " | edge count: " << mesh.edges.size() << "\n\n";

	// print table header
	std::cout << std::left << std::setw(20) << "workload"
		<< std::right << std::setw(10) << "vertices"
		<< std::setw(15) << "CPU (ms)"
		<< std::setw(18) << "GPU total (ms)"
		<< std::setw(13) << "H->D (ms)"
		<< std::setw(15) << "Kernel (ms)"
		<< std::setw(13) << "D->H (ms)"
		<< std::setw(17) << "Kernel speedup"
		<< std::setw(16) << "Total speedup"
		<< "\n";
	std::cout << std::string(137, '-') << "\n";

	// benchmark loaded mesh
	if (!mesh.verts.empty()) {
		report.rows.push_back(benchmarkWorkload("loaded mesh", mesh.verts, mvp, rd.w, rd.h, nearW, iterations));
	}

	// test multiple synthetic workload sizes for scaling analysis
	std::vector<int> workloadSizes = {
	1000, 2000, 3000, 4000, 5000, 6000, 7000, 8000, 9000, 10000,
	20000, 30000, 40000, 50000,	75000, 100000, 200000, 300000, 400000, 500000
	};

	for (int size : workloadSizes) {
		std::vector<Point3D> syntheticVerts(size);
		for (int i = 0; i < size; i++) {
			float fi = (float)i;
			syntheticVerts[i] = Point3D(sinf(fi) * 10.0f, cosf(fi) * 10.0f, sinf(fi * 0.5f) * 10.0f);
		}
		std::string label = "synthetic (" + std::to_string(size / 1000) + "k)";
		report.rows.push_back(benchmarkWorkload(label, syntheticVerts, mvp, rd.w, rd.h, nearW, iterations));
	}

	std::cout << "note: total speedup = cpu time / (h->d + kernel + d->h)\n";
	std::cout << "note: kernel speedup = cpu time / kernel time\n";
	std::cout.flush();

	report.valid = true;
	return report;
}
