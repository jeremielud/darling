// Copyright (C) 2026 Darling developers
//
// vDSP_vasm, vDSP_vsmsa, vDSP_vmaxmg, vDSP_polar, vDSP_rect, vDSP_zvcma, vDSP_fft_zrop and vDSP_fft_zropt, against the
// formulas in their documentation (https://developer.apple.com/documentation/accelerate/vdsp). The FFT is compared with
// the discrete Fourier transform computed here; the forward real transform is documented to be scaled by 2.
#include <Accelerate/Accelerate.h>
#include <math.h>
#include <stdio.h>

static int failures;

static void check(const char* what, int i, double got, double expected)
{
	if (fabs(got - expected) > 1e-4 * (1 + fabs(expected)))
	{
		printf("FAIL: %s[%d] = %g, expected %g\n", what, i, got, expected);
		failures++;
	}
}

enum { COUNT = 5, LOG2N = 6, N = 1 << LOG2N, HALF = N / 2 };

int main(void)
{
	const float a[2 * COUNT] = { 1, 9, -2, 9, 3, 9, -4, 9, 0, 9 }, b[COUNT] = { 5, 1, -7, -4, 0.5f };
	const float factor = 2.5f, term = -1;
	float out[3 * COUNT];

	vDSP_vasm(a, 2, b, 1, &factor, out, 3, COUNT);
	for (int i = 0; i < COUNT; i++)
		check("vasm", i, out[3 * i], (a[2 * i] + b[i]) * factor);
	vDSP_vsmsa(a, 2, &factor, &term, out, 3, COUNT);
	for (int i = 0; i < COUNT; i++)
		check("vsmsa", i, out[3 * i], a[2 * i] * factor + term);
	vDSP_vmaxmg(a, 2, b, 1, out, 1, COUNT);
	for (int i = 0; i < COUNT; i++)
		check("vmaxmg", i, out[i], fmax(fabs(a[2 * i]), fabs(b[i])));

	// a length of zero writes nothing
	out[0] = 42;
	vDSP_vasm(a, 1, b, 1, &factor, out, 1, 0);
	vDSP_vsmsa(a, 1, &factor, &term, out, 1, 0);
	vDSP_vmaxmg(a, 1, b, 1, out, 1, 0);
	check("length 0", 0, out[0], 42);

	const float points[8] = { 3, 4, -1, 0, 0, -2, -5, 12 };
	float polar[8], rect[8];

	vDSP_polar(points, 2, polar, 2, 4);
	for (int i = 0; i < 8; i += 2)
	{
		check("polar distance", i, polar[i], hypot(points[i], points[i + 1]));
		check("polar angle", i, polar[i + 1], atan2(points[i + 1], points[i]));
	}
	vDSP_rect(polar, 2, rect, 2, 4);
	for (int i = 0; i < 8; i++)
		check("rect", i, rect[i], points[i]);

	float ar[3] = { 1, 2, -3 }, ai[3] = { 4, -5, 6 }, br[3] = { 7, 8, 9 }, bi[3] = { -1, 2, 0.5f };
	float cr[3] = { 10, 20, 30 }, ci[3] = { -10, -20, -30 }, dr[3], di[3];
	DSPSplitComplex A = { ar, ai }, B = { br, bi }, C = { cr, ci }, D = { dr, di };

	vDSP_zvcma(&A, 1, &B, 1, &C, 1, &D, 1, 3);
	for (int i = 0; i < 3; i++)
	{
		check("zvcma real", i, dr[i], ar[i] * br[i] + ai[i] * bi[i] + cr[i]);
		check("zvcma imaginary", i, di[i], ar[i] * bi[i] - ai[i] * br[i] + ci[i]);
	}

	float signal[N], inR[HALF], inI[HALF], outR[HALF], outI[HALF], backR[HALF], backI[HALF], bufferR[HALF], bufferI[HALF];
	DSPSplitComplex in = { inR, inI }, spectrum = { outR, outI }, back = { backR, backI }, buffer = { bufferR, bufferI };
	FFTSetup setup = vDSP_create_fftsetup(LOG2N, kFFTRadix2);

	for (int i = 0; i < N; i++)
		signal[i] = sin(i * 0.7) + 0.3 * cos(i * 1.9) + 0.1;
	for (int with = 0; with < 2; with++)
	{
		vDSP_ctoz((const DSPComplex*) signal, 2, &in, 1, HALF);
		if (with)
			vDSP_fft_zropt(setup, &in, 1, &spectrum, 1, &buffer, LOG2N, kFFTDirection_Forward);
		else
			vDSP_fft_zrop(setup, &in, 1, &spectrum, 1, LOG2N, kFFTDirection_Forward);
		for (int i = 0; i < HALF; i++)
		{
			check("input left alone, real", i, inR[i], signal[2 * i]);
			check("input left alone, imaginary", i, inI[i], signal[2 * i + 1]);
		}
		for (int k = 0; k <= HALF; k++)
		{
			double re = 0, im = 0;
			for (int i = 0; i < N; i++)
			{
				re += signal[i] * cos(2 * M_PI * k * i / N);
				im -= signal[i] * sin(2 * M_PI * k * i / N);
			}
			// the zero frequency and the Nyquist one are real, and share the first element
			if (k == 0)
				check("spectrum, zero frequency", k, outR[0], 2 * re);
			else if (k == HALF)
				check("spectrum, Nyquist frequency", k, outI[0], 2 * re);
			else
			{
				check("spectrum real", k, outR[k], 2 * re);
				check("spectrum imaginary", k, outI[k], 2 * im);
			}
		}
		if (with)
			vDSP_fft_zropt(setup, &spectrum, 1, &back, 1, &buffer, LOG2N, kFFTDirection_Inverse);
		else
			vDSP_fft_zrop(setup, &spectrum, 1, &back, 1, LOG2N, kFFTDirection_Inverse);
		for (int i = 0; i < HALF; i++)
		{
			check("round trip, even", i, backR[i] / (2 * N), signal[2 * i]);
			check("round trip, odd", i, backI[i] / (2 * N), signal[2 * i + 1]);
		}
	}
	vDSP_destroy_fftsetup(setup);

	if (!failures)
		printf("PASS\n");
	return failures != 0;
}
