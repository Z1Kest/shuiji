#pragma once
#include <vector>

struct PipelineState {
    std::vector<double> H;
    std::vector<double> Q;
    PipelineState(int nodes) : H(nodes, 0.0), Q(nodes, 0.0) {}
};