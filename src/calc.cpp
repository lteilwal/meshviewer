// calc.cpp - matrix transformations, orbit camera, projection setup, clipping, cpu vertex processing

#include "calc.h"
#include <algorithm>
#include <chrono>
#include <cmath>

static const float PI = 3.14159265359f;

// create identity matrix
Mat4 Mat4::identity() {
	Mat4 res;
	for (int i = 0; i < 4; i++) {
		res.m[i][i] = 1.0f;
	}
	return res;
}

// multiply two 4x4 matrices
Mat4 Mat4::multiply(const Mat4& a, const Mat4& b) {
	Mat4 res;
	for (int row = 0; row < 4; row++) {
		for (int col = 0; col < 4; col++) {
			res.m[row][col] = 0.0f;
			for (int k = 0; k < 4; k++) {
				res.m[row][col] += a.m[row][k] * b.m[k][col];
			}
		}
	}
	return res;
}

// create translation matrix
Mat4 Mat4::makeTranslation(float tx, float ty, float tz) {
	Mat4 res = identity();
	res.m[0][3] = tx;
	res.m[1][3] = ty;
	res.m[2][3] = tz;
	return res;
}

// create scale matrix
Mat4 Mat4::makeScale(float sx, float sy, float sz) {
	Mat4 res = identity();
	res.m[0][0] = sx;
	res.m[1][1] = sy;
	res.m[2][2] = sz;
	return res;
}

// create rotation matrix around x-axis
Mat4 Mat4::makeRotateX(float angleDeg) {
	Mat4 res = identity();
	float rad = angleDeg * (PI / 180.0f);
	float c = cosf(rad);
	float s = sinf(rad);
	res.m[1][1] = c;
	res.m[1][2] = -s;
	res.m[2][1] = s;
	res.m[2][2] = c;
	return res;
}

// create rotation matrix around y-axis
Mat4 Mat4::makeRotateY(float angleDeg) {
	Mat4 res = identity();
	float rad = angleDeg * (PI / 180.0f);
	float c = cosf(rad);
	float s = sinf(rad);
	res.m[0][0] = c;
	res.m[0][2] = s;
	res.m[2][0] = -s;
	res.m[2][2] = c;
	return res;
}

// create rotation matrix around z-axis
Mat4 Mat4::makeRotateZ(float angleDeg) {
	Mat4 res = identity();
	float rad = angleDeg * (PI / 180.0f);
	float c = cosf(rad);
	float s = sinf(rad);
	res.m[0][0] = c;
	res.m[0][1] = -s;
	res.m[1][0] = s;
	res.m[1][1] = c;
	return res;
}

// create perspective projection matrix
Mat4 Mat4::makePerspective(float fovDeg, float aspect, float nearZ, float farZ) {
	Mat4 res;
	float rad = (fovDeg * 0.5f) * (PI / 180.0f);
	float tanHalfFov = tanf(rad);
	res.m[0][0] = 1.0f / (aspect * tanHalfFov);
	res.m[1][1] = 1.0f / tanHalfFov;
	res.m[2][2] = -(farZ + nearZ) / (farZ - nearZ);
	res.m[2][3] = -(2.0f * farZ * nearZ) / (farZ - nearZ);
	res.m[3][2] = -1.0f;
	return res;
}
/*
 *   [  1 / (aspect * tanHalfFov) ,        0       ,                0                ,                  0                   ]
 *   [             0              , 1 / tanHalfFov ,                0                ,                  0                   ]
 *   [             0              ,        0       , -(farZ + nearZ) / (farZ - nearZ), -(2 * farZ * nearZ) / (farZ - nearZ) ]
 *   [             0              ,        0       ,               -1                ,                  0                   ]
 */

// compute model matrix from position, rotation, and scale
Mat4 Transform::getModelMatrix() const {
	Mat4 s = Mat4::makeScale(scale.x, scale.y, scale.z);
	Mat4 rx = Mat4::makeRotateX(rotation.x);
	Mat4 ry = Mat4::makeRotateY(rotation.y);
	Mat4 rz = Mat4::makeRotateZ(rotation.z);
	Mat4 t = Mat4::makeTranslation(position.x, position.y, position.z);

	// combine transformations in order: scale, rotate, translate
	Mat4 rot = Mat4::multiply(rz, Mat4::multiply(ry, rx));
	Mat4 model = Mat4::multiply(t, Mat4::multiply(rot, s));
	return model;
}

// compute view matrix from camera orbit parameters.
// view = T(0,0,-d) * Rx(pitch) * Ry(-yaw)
// (inverse of the camera placement eye = Ry(yaw) * Rx(-pitch) * (0,0,d); the orbit centre is the origin)
Mat4 Camera::getViewMatrix() const {
	Mat4 rYaw = Mat4::makeRotateY(-yaw);
	Mat4 rPitch = Mat4::makeRotateX(pitch);
	Mat4 tDist = Mat4::makeTranslation(0.0f, 0.0f, -distance);

	// combine camera transformations
	return Mat4::multiply(tDist, Mat4::multiply(rPitch, rYaw));
}

static const float DEG2RAD = 3.14159265359f / 180.0f;

Point3D Camera::eyePosition() const {
	float yawR = yaw * DEG2RAD;
	float pitchR = pitch * DEG2RAD;
	return Point3D(
		distance * cosf(pitchR) * sinf(yawR),
		distance * sinf(pitchR),
		distance * cosf(pitchR) * cosf(yawR));
}

void Camera::orbit(float dYawDeg, float dPitchDeg) {
	yaw += dYawDeg;
	pitch += dPitchDeg;
	pitch = std::max(-kMaxPitchDeg, std::min(kMaxPitchDeg, pitch));
}

void Camera::zoom(float factor, float minDist, float maxDist) {
	distance = std::max(minDist, std::min(maxDist, distance * factor));
}

void Camera::resetView(float boundRadius, float aspect) {
	yaw = 45.0f;
	pitch = kIsoPitchDeg;
	distance = fitDistance(boundRadius, aspect);
}

float fitDistance(float boundRadius, float aspect) {
	if (boundRadius <= 0.0f) {
		return 25.0f;
	}
	if (aspect < 0.01f) {
		aspect = 0.01f;
	}
	// the sphere must fit the narrower of the vertical and horizontal half-angles
	float halfV = kFovDeg * 0.5f * DEG2RAD;
	float halfH = atanf(aspect * tanf(halfV));
	float halfMin = std::min(halfV, halfH);
	return 1.1f * boundRadius / sinf(halfMin);
}

float minZoomDistance(float boundRadius) {
	return (boundRadius > 0.0f) ? 0.05f * boundRadius : 1.0f;
}

float maxZoomDistance(float boundRadius) {
	return (boundRadius > 0.0f) ? boundRadius * 100.0f : 1000.0f;
}

ProjectionPlanes computeProjectionPlanes(const Camera& camera, float boundRadius) {
	ProjectionPlanes p;
	p.nearZ = (boundRadius > 0.0f) ? 0.01f * boundRadius : 0.1f;
	p.farZ = std::max(p.nearZ * 10.0f, (camera.distance + 2.0f * boundRadius) * 2.0f);
	return p;
}

Mat4 computeMVP(const Transform& model, const Camera& camera, float aspect, float boundRadius, float* nearOut) {
	Mat4 viewProj = computeViewProj(camera, aspect, boundRadius, nearOut);
	return Mat4::multiply(viewProj, model.getModelMatrix());
}

Mat4 computeViewProj(const Camera& camera, float aspect, float boundRadius, float* nearOut) {
	ProjectionPlanes planes = computeProjectionPlanes(camera, boundRadius);
	if (nearOut != nullptr) {
		*nearOut = planes.nearZ;
	}
	Mat4 proj = Mat4::makePerspective(kFovDeg, aspect, planes.nearZ, planes.farZ);
	return Mat4::multiply(proj, camera.getViewMatrix());
}

static void clipXYZW(const Mat4& mvp, const Point3D& p, float out[4]) {
	for (int r = 0; r < 4; r++) {
		out[r] = mvp.m[r][0] * p.x + mvp.m[r][1] * p.y + mvp.m[r][2] * p.z + mvp.m[r][3];
	}
}

// perspective divide and viewport mapping (no clamping: callers clip the 2d segment instead)
static Point2D clipToScreen(const float c[4], int w, int h) {
	Point2D s;
	s.x = (c[0] / c[3] + 1.0f) * 0.5f * (float)w;
	s.y = (1.0f - c[1] / c[3]) * 0.5f * (float)h;
	return s;
}

bool projectToScreen(const Mat4& mvp, const Point3D& p, float nearW, int w, int h, Point2D& out) {
	float c[4];
	clipXYZW(mvp, p, c);
	if (c[3] < nearW) {
		return false;
	}
	out = clipToScreen(c, w, h);
	return true;
}

bool clipSegmentToRect(Point2D& a, Point2D& b, float xmin, float ymin, float xmax, float ymax) {
	// points on the segment: p(t) = a + t * (b - a), t in [0, 1]. each rectangle side gives one
	// inequality p * dir <= q; entering sides raise t0, leaving sides lower t1.
	float dx = b.x - a.x;
	float dy = b.y - a.y;
	float p[4] = { -dx, dx, -dy, dy };
	float q[4] = { a.x - xmin, xmax - a.x, a.y - ymin, ymax - a.y };
	float t0 = 0.0f;
	float t1 = 1.0f;
	for (int i = 0; i < 4; i++) {
		if (p[i] == 0.0f) {
			if (q[i] < 0.0f) {
				return false;   // parallel to this side and outside it
			}
			continue;
		}
		float t = q[i] / p[i];
		if (p[i] < 0.0f) {
			t0 = std::max(t0, t);
		}
		else {
			t1 = std::min(t1, t);
		}
		if (t0 > t1) {
			return false;
		}
	}
	Point2D a0 = a;
	a = Point2D(a0.x + t0 * dx, a0.y + t0 * dy);
	b = Point2D(a0.x + t1 * dx, a0.y + t1 * dy);
	return true;
}

bool clipSegmentToViewport(Point2D& a, Point2D& b, int w, int h) {
	const float margin = 4.0f;
	return clipSegmentToRect(a, b, -margin, -margin, (float)w + margin, (float)h + margin);
}

bool clipSegmentToScreen(const Mat4& mvp, const Point3D& a, const Point3D& b, float nearW, int w, int h, Point2D& outA, Point2D& outB) {
	float ca[4], cb[4];
	clipXYZW(mvp, a, ca);
	clipXYZW(mvp, b, cb);

	bool aIn = ca[3] >= nearW;
	bool bIn = cb[3] >= nearW;
	if (!aIn && !bIn) {
		return false;
	}

	// replace the endpoint behind the near plane by the point where the segment crosses w = nearW.
	// clip-space coordinates are affine in the segment parameter, so interpolating them linearly is exact.
	if (!aIn) {
		float t = (nearW - ca[3]) / (cb[3] - ca[3]);
		for (int i = 0; i < 4; i++) {
			ca[i] = ca[i] + t * (cb[i] - ca[i]);
		}
		ca[3] = nearW;
	}
	else if (!bIn) {
		float t = (nearW - cb[3]) / (ca[3] - cb[3]);
		for (int i = 0; i < 4; i++) {
			cb[i] = cb[i] + t * (ca[i] - cb[i]);
		}
		cb[3] = nearW;
	}

	// both ends are now in front of the eye, so the projected segment is a straight 2d segment:
	// clipping it in pixel space keeps the exact direction
	outA = clipToScreen(ca, w, h);
	outB = clipToScreen(cb, w, h);
	return clipSegmentToViewport(outA, outB, w, h);
}

// transform vertex buffer on cpu and measure execution time
float transformVerticesCPU(const std::vector<Point3D>& verts3D, std::vector<Point2D>& verts2D, const Mat4& mvp, int w, int h, float nearW) {
	size_t count = verts3D.size();
	verts2D.resize(count);

	// record start timestamp for cpu execution
	auto start = std::chrono::high_resolution_clock::now();

	// iterate over vertices and apply mvp transformation
	for (size_t i = 0; i < count; i++) {
		const Point3D& in = verts3D[i];
		float x = mvp.m[0][0] * in.x + mvp.m[0][1] * in.y + mvp.m[0][2] * in.z + mvp.m[0][3];
		float y = mvp.m[1][0] * in.x + mvp.m[1][1] * in.y + mvp.m[1][2] * in.z + mvp.m[1][3];
		float wClip = mvp.m[3][0] * in.x + mvp.m[3][1] * in.y + mvp.m[3][2] * in.z + mvp.m[3][3];

		if (wClip >= nearW) {
			float ndcX = x / wClip;
			float ndcY = y / wClip;
			verts2D[i].x = (ndcX + 1.0f) * 0.5f * (float)w;
			verts2D[i].y = (1.0f - ndcY) * 0.5f * (float)h;
		}
		else {
			verts2D[i].x = -9999.0f;
			verts2D[i].y = -9999.0f;
		}
	}

	// record end timestamp for cpu execution
	auto end = std::chrono::high_resolution_clock::now();
	return std::chrono::duration<float, std::milli>(end - start).count();
}
