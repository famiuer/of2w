// Unit test for froudeScaling.hpp: g++ -std=c++17 -I.. froudeScaling_test.cpp
#include "froudeScaling.hpp"
#include <cstdio>
#include <cstring>

static int fails = 0;
static void near(const char* what, double got, double want, double rel = 1e-13)
{
    const double err = std::fabs(got - want), ref = std::fmax(std::fabs(want), 1e-300);
    if (err/ref > rel) { std::printf("FAIL %s: got %.17g want %.17g\n", what, got, want); ++fails; }
}

int main()
{
    of2::FroudeScaling s;

    // --- identity must not change a single bit --------------------------------
    {
        double d[6] = {0.1, -0.2, 0.3, 0.01, 0.087266462599716474, -0.03};
        double v[6] = {1.1, 1.2, 1.3, 0.11, 0.12, 0.13};
        double a[6] = {2.1, 2.2, 2.3, 0.21, 0.22, 0.23};
        double F[3] = {1e5, -2e5, 3e6}, M[3] = {4e7, 5e7, -6e7};
        double d0[6], v0[6], a0[6], F0[3], M0[3];
        std::memcpy(d0, d, sizeof d); std::memcpy(v0, v, sizeof v); std::memcpy(a0, a, sizeof a);
        std::memcpy(F0, F, sizeof F); std::memcpy(M0, M, sizeof M);
        s.motionToFull(d, v, a); s.loadToModel(F, M);
        if (std::memcmp(d0, d, sizeof d) || std::memcmp(v0, v, sizeof v) || std::memcmp(a0, a, sizeof a)
         || std::memcmp(F0, F, sizeof F) || std::memcmp(M0, M, sizeof M) || s.timeToFull(0.37) != 0.37)
        { std::printf("FAIL identity is not bit-exact\n"); ++fails; }
    }

    // --- rejects non-positive / non-finite lambda ------------------------------
    if (s.set(0.0) || s.set(-50.0) || s.set(std::nan("")) || s.lambda() != 1.0)
    { std::printf("FAIL bad lambda accepted\n"); ++fails; }

    // --- 1:50 ------------------------------------------------------------------
    if (!s.set(50.0)) { std::printf("FAIL set(50)\n"); ++fails; }
    const double L = 50.0, R = std::sqrt(50.0);
    {
        double d[6] = {0.02, 0.04, -0.06, 0.01, 0.0872664625997, -0.03};
        double v[6] = {0.1, 0.2, 0.3, 0.7, 0.8, 0.9};
        double a[6] = {1.0, 2.0, 3.0, 5.0, 6.0, 7.0};
        s.motionToFull(d, v, a);
        near("surge", d[0], 1.0);  near("sway", d[1], 2.0);  near("heave", d[2], -3.0);
        near("roll", d[3], 0.01);  near("pitch", d[4], 0.0872664625997);  near("yaw", d[5], -0.03);
        near("vx", v[0], 0.1*R);   near("vz", v[2], 0.3*R);
        near("wx", v[3], 0.7/R);   near("wz", v[5], 0.9/R);
        near("ax", a[0], 1.0);     near("az", a[2], 3.0);
        near("alx", a[3], 5.0/L);  near("alz", a[5], 7.0/L);
    }
    {
        double F[3] = {125000.0, -250000.0, 5903547.6}, M[3] = {6.25e6, 53503331.0, -1.25e7};
        s.loadToModel(F, M);
        near("Fx", F[0], 1.0);  near("Fy", F[1], -2.0);  near("Fz", F[2], 5903547.6/125000.0);
        near("Mx", M[0], 1.0);  near("My", M[1], 53503331.0/6.25e6);  near("Mz", M[2], -2.0);
    }
    near("time", s.timeToFull(0.001767767), 0.001767767*R);

    // --- physical consistency checks -------------------------------------------
    // (1) a point at CFD radius r rotating at CFD rate w: full-scale tangential
    //     speed (w/R)*(r*L) must equal the Froude-scaled CFD speed (w*r)*R.
    { const double r = 0.4, w = 0.9; near("v = w x r", (w/R)*(r*L), (w*r)*R); }
    // (2) centripetal acceleration w^2 r is scale-invariant.
    { const double r = 0.4, w = 0.9; near("w^2 r", (w/R)*(w/R)*(r*L), w*w*r); }
    // (3) tangential acceleration alpha*r is scale-invariant.
    { const double r = 0.4, al = 6.0; near("alpha r", (al/L)*(r*L), al*r); }
    // (4) moment transfer commutes with scaling: (M + r x F) scaled by 1/L^4
    //     equals M/L^4 + (r/L) x (F/L^3)  (1-D lever-arm form).
    { const double Mfull = 5.0e7, Ffull = 3.0e5, rfull = 10.0;
      near("moment transfer", (Mfull + rfull*Ffull)/(L*L*L*L),
           Mfull/(L*L*L*L) + (rfull/L)*(Ffull/(L*L*L))); }
    // (5) displacement advanced over one step: v_full*dt_full = (v*dt)*L.
    { const double v = 0.3, dt = 0.001; near("v dt", (v*R)*s.timeToFull(dt), v*dt*L); }
    // (6) angle advanced over one step is scale-invariant: w_full*dt_full = w*dt.
    { const double w = 0.9, dt = 0.001; near("w dt", (w/R)*s.timeToFull(dt), w*dt); }

    if (fails) { std::printf("froudeScaling_test: %d FAILED\n", fails); return 1; }
    std::printf("froudeScaling_test: all passed\n");
    return 0;
}
