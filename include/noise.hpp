#pragma once
#include <algorithm>
#include <numeric>
#include <random>

typedef unsigned char byte;

struct Noise {
	byte p[512];

	void seed(unsigned long seed) {
		std::iota(p, p + 256, 0);
		std::shuffle(p, p + 256, std::mt19937{seed});
		for (int i = 0; i < 256; ++i) p[i + 256] = p[i];
	}

	static inline constexpr float fade(float t) {
		return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
	}

	static inline constexpr float lerp(float a, float b, float t) {
		return a + (b - a) * t;
	}

	static inline constexpr float grad(byte h, float x, float y, float z) {
		h &= 15;
		float u = (h < 8 ? x : y);
		float v = (h < 4 ? y : (h == 12 || h == 14 ? x : z));
		return ((h & 1) ? -u : u) + ((h & 2) ? -v : v);
	}

	float noise(int octaves, float freq, float x, float y = 0.53214f, float z = 0.18531f) const {
		float result = 0.0f, amp = 1.0f, total = 0.0f;
		for (int i = 0; i < octaves; ++i, amp *= 0.5f, freq *= 2.0f) {
			float kx = freq * x, ky = freq * y, kz = freq * z;
			float dx = std::floor(kx), fx = (kx - dx), u = fade(fx);
			float dy = std::floor(ky), fy = (ky - dy), v = fade(fy);
			float dz = std::floor(kz), fz = (kz - dz), w = fade(fz);

			byte X = (int)dx & 255, Y = (int)dy & 255, Z = (int)dz & 255;
			byte a = p[X] + Y, b = p[X + 1] + Y, aa = p[a] + Z, ab = p[a + 1] + Z, ba = p[b] + Z, bb = p[b + 1] + Z;

			float x0 = lerp(grad(p[aa], fx, fy, fz), grad(p[ba], fx-1, fy, fz), u);
			float x1 = lerp(grad(p[ab], fx, fy-1, fz), grad(p[bb], fx-1, fy-1, fz), u);
			float x2 = lerp(grad(p[aa+1], fx, fy, fz-1), grad(p[ba+1], fx-1, fy, fz-1), u);
			float x3 = lerp(grad(p[ab+1], fx, fy-1, fz-1), grad(p[bb+1], fx-1, fy-1, fz-1), u);
			result += lerp(lerp(x0, x1, v), lerp(x2, x3, v), w) * amp;
			total += amp;
		}
		return (result / total + 1.0f) * 0.5f;	
	}
};
