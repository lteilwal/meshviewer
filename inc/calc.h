/*
 * calc.h - matrices, transform, orbit camera, projection setup and segment clipping
 *
 * pure maths: no sdl, imgui or cuda runtime dependency (Mat4 is host/device so the
 * cuda kernel can take it by value).
 *
 * conventions: y-up world, right-handed, column vectors (p' = M * p), row-major storage,
 * camera looks down -z in view space, screen origin top-left with y down.
 */

#pragma once
#include <vector>
#include "point.h"

// simple 4x4 matrix for 3d transformations with cuda host/device compatibility
struct Mat4 {
	float m[4][4];

	// default constructor initializes matrix elements to zero
	CUDA_HOST_DEV Mat4() {
		for (int i = 0; i < 4; i++) {
			for (int j = 0; j < 4; j++) {
				m[i][j] = 0.0f;
			}
		}
	}

	// returns 4x4 identity matrix
	static Mat4 identity();

	// multiplies two 4x4 matrices
	static Mat4 multiply(const Mat4& a, const Mat4& b);

	// creates translation matrix from offsets
	static Mat4 makeTranslation(float tx, float ty, float tz);

	// creates scale matrix from factors
	static Mat4 makeScale(float sx, float sy, float sz);

	// creates x-axis rotation matrix from angle in degrees
	static Mat4 makeRotateX(float angleDeg);

	// creates y-axis rotation matrix from angle in degrees
	static Mat4 makeRotateY(float angleDeg);

	// creates z-axis rotation matrix from angle in degrees
	static Mat4 makeRotateZ(float angleDeg);

	// creates perspective projection matrix
	static Mat4 makePerspective(float fovDeg, float aspect, float nearZ, float farZ);
};

// vertical field of view used everywhere (renderer, benchmark, camera fitting)
constexpr float kFovDeg = 60.0f;

// pitch of the (1,1,1) viewing direction: atan(1 / sqrt(2)) in degrees
constexpr float kIsoPitchDeg = 35.26439f;

// object-specific transformation. the viewer never changes it (navigation only moves the camera),
// so in practice the model matrix is the identity.
struct Transform {
	Point3D position = { 0.0f, 0.0f, 0.0f };
	Point3D rotation = { 0.0f, 0.0f, 0.0f };
	Point3D scale = { 1.0f, 1.0f, 1.0f };

	// generates 4x4 model matrix
	Mat4 getModelMatrix() const;
};

// orbit camera: always looks at the world origin (the fixed centre of the object) from a point on
// a sphere around it. there is no target to move: the camera can orbit and zoom, never translate.
// eye = distance * (cos(pitch) sin(yaw), sin(pitch), cos(pitch) cos(yaw))
// yaw 0 / pitch 0 puts the camera on +z looking toward -z. positive pitch is above the origin.
struct Camera {
	float yaw = 45.0f;
	float pitch = kIsoPitchDeg;
	float distance = 25.0f;

	// generates 4x4 view matrix
	Mat4 getViewMatrix() const;

	// world-space camera position
	Point3D eyePosition() const;

	// change the orbit angles in degrees: yaw = horizontal (azimuth about +y), pitch = vertical
	// (elevation). pitch is clamped to +-kMaxPitchDeg so the camera never passes over a pole and flips
	void orbit(float dYawDeg, float dPitchDeg);

	// multiply distance by factor (< 1 zooms in), clamped to [minDist, maxDist]
	void zoom(float factor, float minDist, float maxDist);

	// look at the origin from the (1,1,1) direction with distance fitted so a sphere of
	// boundRadius about the origin fits the viewport. does not touch the model.
	void resetView(float boundRadius, float aspect);
};

// largest allowed elevation magnitude in degrees
constexpr float kMaxPitchDeg = 89.0f;

// distance at which a sphere of radius boundRadius (centred on the look-at point) fits the
// viewport, with 10% margin. falls back to 25 for an empty mesh.
float fitDistance(float boundRadius, float aspect);

// allowed zoom range for a model of this size
float minZoomDistance(float boundRadius);
float maxZoomDistance(float boundRadius);

// near/far planes derived from the model size and camera distance
struct ProjectionPlanes {
	float nearZ;
	float farZ;
};
ProjectionPlanes computeProjectionPlanes(const Camera& camera, float boundRadius);

// model-view-projection matrix for the model. nearOut (optional) receives the near plane distance,
// which is also the clip-space w threshold used to classify vertices in front of the near plane
Mat4 computeMVP(const Transform& model, const Camera& camera, float aspect, float boundRadius, float* nearOut = nullptr);

// view-projection matrix only (for world-space geometry such as the axes)
Mat4 computeViewProj(const Camera& camera, float aspect, float boundRadius, float* nearOut = nullptr);

// project one point to viewport pixels. returns false if it is in front of the near plane (w < nearW)
bool projectToScreen(const Mat4& mvp, const Point3D& p, float nearW, int w, int h, Point2D& out);

// clip a 2d segment to the rectangle [xmin,xmax] x [ymin,ymax] (liang-barsky). the segment keeps its
// direction; only its ends move along it. returns false if no part lies inside the rectangle.
bool clipSegmentToRect(Point2D& a, Point2D& b, float xmin, float ymin, float xmax, float ymax);

// clip a viewport-pixel segment to the viewport (w x h) plus a small margin. used for everything
// handed to sdl so that huge coordinates never reach it (and are never clamped, which would bend lines)
bool clipSegmentToViewport(Point2D& a, Point2D& b, int w, int h);

// project a segment to viewport pixels, clipping it against the near plane (w >= nearW) and then
// against the viewport. returns false if no part is visible.
bool clipSegmentToScreen(const Mat4& mvp, const Point3D& a, const Point3D& b, float nearW, int w, int h, Point2D& outA, Point2D& outB);

// transform vector of 3d vertices on cpu and return execution time in milliseconds.
// vertices with clip w < nearW get the sentinel (-9999, -9999)
float transformVerticesCPU(const std::vector<Point3D>& verts3D, std::vector<Point2D>& verts2D, const Mat4& mvp, int w, int h, float nearW);
