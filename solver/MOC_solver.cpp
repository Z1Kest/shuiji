#include "MOC_solver.h"
#include "../pipeline&definition/parameters_definition.h"
#include <cmath>

static bool pump1_active = true;
static bool pump2_active = true;
static const double PRESSURE_LIMIT_H = 10.0e6 / (parameters_definition::density * parameters_definition::gravity); // 10 MPa -> m

void MOC_solver::calcForwardCoeffs(const PipelineState& prev,
                                int i, double cw, double dx,
                                double& r_qian, double& s_qian) {
    r_qian = prev.H[i-1] + cw * prev.Q[i-1];
    s_qian = cw + parameters_definition::F_coeff * dx * std::pow(std::abs(prev.Q[i-1]), 0.75);
}

void MOC_solver::calcBackwardCoeffs(const PipelineState& prev,
                                int i, double cw, double dx,
                                double& r_hou, double& s_hou) {
    r_hou = prev.H[i+1] - cw * prev.Q[i+1];
    s_hou = cw + parameters_definition::F_coeff * dx * std::pow(std::abs(prev.Q[i+1]), 0.75);
}

void MOC_solver::stepForward(const PipelineState& p1_prev, const PipelineState& p2_prev,
                        PipelineState& p1_next, PipelineState& p2_next,
                        double t, double kv_value) {
    for (int i = 1; i < parameters_definition::N1; i++) {
        double r_qian, s_qian, r_hou, s_hou;
        calcForwardCoeffs(p1_prev, i, parameters_definition::Cw1, parameters_definition::L1_Dx, r_qian, s_qian);
        calcBackwardCoeffs(p1_prev, i, parameters_definition::Cw1, parameters_definition::L1_Dx, r_hou, s_hou);
        
        p1_next.Q[i] = (r_qian - r_hou) / (s_qian + s_hou);
        p1_next.H[i] = r_qian - s_qian * p1_next.Q[i];
    }
    
    for (int i = 1; i < parameters_definition::N2; i++) {
        double r_qian, s_qian, r_hou, s_hou;
        calcForwardCoeffs(p2_prev, i, parameters_definition::Cw2, parameters_definition::L2_Dx, r_qian, s_qian);
        calcBackwardCoeffs(p2_prev, i, parameters_definition::Cw2, parameters_definition::L2_Dx, r_hou, s_hou);

        p2_next.Q[i] = (r_qian - r_hou) / (s_qian + s_hou);
        p2_next.H[i] = r_qian - s_qian * p2_next.Q[i];
    }

    // 首站边界
    {
        double r_hou, s_hou;
        calcBackwardCoeffs(p1_prev, 0, parameters_definition::Cw1, parameters_definition::L1_Dx, r_hou, s_hou);
        double h_tank = 30.0;
        double h_pump = pump1_active ? 550.0 : 0.0;
        double k_v100 = 1.75;

        double discriminant = s_hou * s_hou - 4.0 * k_v100 * (r_hou - h_tank - h_pump);
        if (discriminant < 0) discriminant = 0;
        p1_next.Q[0] = (-s_hou + std::sqrt(discriminant)) / (2.0 * k_v100);
        if (p1_next.Q[0] < 0) p1_next.Q[0] = 0;
        p1_next.H[0] = r_hou + s_hou * p1_next.Q[0];

        // 超压保护：首站出站压力超过10MPa则停泵
        if (pump1_active && p1_next.H[0] > PRESSURE_LIMIT_H) {
            pump1_active = false;
        }
    }

    // 中间站边界
    {
        double r_qian1, s_qian1, r_hou2, s_hou2;
        calcForwardCoeffs(p1_prev, parameters_definition::N1, parameters_definition::Cw1, parameters_definition::L1_Dx, r_qian1, s_qian1);
        calcBackwardCoeffs(p2_prev, 0, parameters_definition::Cw2, parameters_definition::L2_Dx, r_hou2, s_hou2);

        double s_sum = s_qian1 + s_hou2;

        if (pump2_active) {
            double A2 = 373.0, B2 = 648.2;
            double discriminant = s_sum * s_sum + 4.0 * B2 * (A2 + r_qian1 - r_hou2);
            if (discriminant < 0) discriminant = 0;
            double q_mid = (-s_sum + std::sqrt(discriminant)) / (2.0 * B2);

            p1_next.Q[parameters_definition::N1] = q_mid;
            p2_next.Q[0] = q_mid;
            p1_next.H[parameters_definition::N1] = r_qian1 - s_qian1 * q_mid;
            p2_next.H[0] = r_hou2 + s_hou2 * q_mid;

            // 超压保护：中间站出站压力超过10MPa则旁通
            if (p2_next.H[0] > PRESSURE_LIMIT_H) {
                pump2_active = false;
            }
        } else {
            // 旁通模式：泵不工作，H和Q连续
            double q_mid = (r_qian1 - r_hou2) / s_sum;
            p1_next.Q[parameters_definition::N1] = q_mid;
            p2_next.Q[0] = q_mid;
            double h_mid = r_qian1 - s_qian1 * q_mid;
            p1_next.H[parameters_definition::N1] = h_mid;
            p2_next.H[0] = h_mid;
        }
    }

    // 末站边界
    {
        double r_qian2, s_qian2;
        calcForwardCoeffs(p2_prev, parameters_definition::N2, parameters_definition::Cw2, parameters_definition::L2_Dx, r_qian2, s_qian2);
        double h_out = 0.4e6 / (parameters_definition::density * parameters_definition::gravity);

        if (kv_value >= 1.0e9) {
            // 阀门完全关闭
            p2_next.Q[parameters_definition::N2] = 0.0;
        } else {
            double discriminant = s_qian2 * s_qian2 - 4.0 * kv_value * (h_out - r_qian2);
            if (discriminant < 0) discriminant = 0;
            p2_next.Q[parameters_definition::N2] = (-s_qian2 + std::sqrt(discriminant)) / (2.0 * kv_value);
        }
        p2_next.H[parameters_definition::N2] = r_qian2 - s_qian2 * p2_next.Q[parameters_definition::N2];
    }
}
