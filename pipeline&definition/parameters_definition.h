#pragma once
#include <cmath>

namespace parameters_definition {
    // conditional parameters
    constexpr double pi = 3.14159265358979323846;
    const double density = 842.1;
    const double gravity = 9.8;
    const double D = 0.457;
    const double deta = 0.0071;
    const double d = D - 2 * deta;
    const double area = pi * d * d / 4.0;

    const double Dt = 1.0;
    const int N1 = 120;
    const int N2 = 80;

    const double F_coeff = 0.0607;
    const double L1_Dx = 130000.0 / N1;
    const double L2_Dx = 88000.0 / N2;

    const double A1 = 130000.0 / N1 * Dt;
    const double A2 = 88000.0 / N2 * Dt;
    const double Cw1 = A1 / (gravity * area);
    const double Cw2 = A2 / (gravity * area);
}