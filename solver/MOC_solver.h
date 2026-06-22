#pragma once
#include "../pipeline&definition/pipeline.h"

class MOC_solver {
public:
    static void calcForwardCoeffs(const PipelineState& prev,
                                int i, double cw, double dx,
                                double& r_qian, double& s_qian);

    static void calcBackwardCoeffs(const PipelineState& prev,
                                int i, double cw, double dx,
                                double& r_hou, double& s_hou);

    static void stepForward(const PipelineState& p1_prev, const PipelineState& p2_prev,
                        PipelineState& p1_next, PipelineState& p2_next,
                        double t, double kv_value);
};