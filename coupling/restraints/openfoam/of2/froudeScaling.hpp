// froudeScaling.hpp — Froude similitude between a model-scale CFD body and a
// full-scale OpenFAST turbine. Dependency-free (unit-tested with g++, see
// test/froudeScaling_test.cpp), like frameAlgebra.hpp.
//
// lambda = (full-scale length) / (CFD length); 50 for a 1:50 CFD model, 1 for
// a full-scale CFD model (identity, bit-for-bit). Same fluids and gravity on
// both sides, so with L = lambda:
//
//   quantity                 CFD -> OpenFAST (full)      exponent of lambda
//   length, displacement     x lambda                     1
//   angle                    unchanged                    0
//   time, time step          x sqrt(lambda)               1/2
//   linear velocity          x sqrt(lambda)               1/2
//   angular velocity         / sqrt(lambda)              -1/2
//   linear acceleration      unchanged                    0
//   angular acceleration     / lambda                    -1
//
//   quantity                 OpenFAST (full) -> CFD
//   force                    / lambda^3                  -3
//   moment                   / lambda^4                  -4
#ifndef OF2_FROUDE_SCALING_HPP
#define OF2_FROUDE_SCALING_HPP

#include <cmath>

namespace of2 {

class FroudeScaling
{
    double lam_  = 1.0;   // lambda
    double sqrt_ = 1.0;   // sqrt(lambda)

public:
    //- Set lambda (> 0). Returns false (and leaves the object unchanged) otherwise.
    bool set(double lambda)
    {
        if (!(lambda > 0.0) || !std::isfinite(lambda)) return false;
        lam_  = lambda;
        sqrt_ = std::sqrt(lambda);
        return true;
    }

    double lambda() const { return lam_; }
    bool   active() const { return lam_ != 1.0; }

    //- CFD time interval -> full-scale (OpenFAST) time interval.
    double timeToFull(double dtCfd) const { return dtCfd*sqrt_; }

    //- CFD platform state -> full-scale platform state, in place.
    //  Layout (ElastoDyn order): [0..2] = surge, sway, heave; [3..5] = roll,
    //  pitch, yaw. disp in (m, rad), vel in (m/s, rad/s), acc in (m/s2, rad/s2).
    void motionToFull(double disp[6], double vel[6], double acc[6]) const
    {
        if (!active()) return;          // identity: leave every bit untouched
        for (int i = 0; i < 3; ++i)
        {
            disp[i]   *= lam_;          // length
            vel[i]    *= sqrt_;         // linear velocity
            // acc[i]   unchanged       // linear acceleration (g is common)
            // disp[i+3] unchanged      // angle
            vel[i+3]  /= sqrt_;         // angular velocity
            acc[i+3]  /= lam_;          // angular acceleration
        }
    }

    //- Full-scale load -> CFD-scale load, in place. Apply to the force and to a
    //  moment taken about a point (the tower base) BEFORE any transfer of the
    //  moment to another reference point with CFD-scale lever arms.
    void loadToModel(double F[3], double M[3]) const
    {
        if (!active()) return;
        const double l3 = lam_*lam_*lam_;
        const double l4 = l3*lam_;
        for (int i = 0; i < 3; ++i)
        {
            F[i] /= l3;
            M[i] /= l4;
        }
    }
};

} // namespace of2
#endif
