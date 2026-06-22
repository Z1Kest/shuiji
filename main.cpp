#include <iostream>
#include <fstream>
#include <cmath>
#include <vector>
#include <string>
#include "solver/MOC_solver.h"
#include "pipeline&definition/parameters_definition.h"

double computeKv(double t) {
    const double Kv_open = 0.5;     
    const double Kv_close = 2.0e10; 
    const double close_time = 10.0;

    if (t <= close_time) {
        // Linear interpolation of Kv^(-0.5) Kv ~ 1/area²
        // Kv(t) = Kv_open / (1 - t/close_time)² 
        double fraction = t / close_time;  // 0 → open, 1 → closed
        double denom = 1.0 - fraction;
        if (denom < 1e-6) return Kv_close;
        return Kv_open / (denom * denom);
    } else {
        return Kv_close;
    }
}

// H_tank + H_pump1 - f*L1*Q^1.75 + H_pump2(Q) - f*L2*Q^1.75 = H_out + Kv*Q^2
// Returns Q0 in m^3/s
double findSteadyStateQ0(double area) {
    double h_tank = 30.0;
    double h_pump1 = 550.0;
    double h_out = 0.4e6 / (parameters_definition::density * parameters_definition::gravity);
    double Kv_open = 0.5;
    double A2 = 373.0, B2 = 648.2;
    double L1 = 130000.0, L2 = 88000.0;
    double f = parameters_definition::F_coeff;

    // Total available head at zero flow
    double H_total_zero = h_tank + h_pump1 + A2 - h_out;  // ~953.5

    // Target Q from velocity 1.5 m/s
    double Q_target = 1.5 * area;  // ~0.231

    // Use binary search to find Q that satisfies energy balance
    double Q_low = 0.001, Q_high = Q_target * 2.0;
    int iter = 0;
    while (iter < 100) {
        double Q_mid = 0.5 * (Q_low + Q_high);
        double H_pump2 = A2 - B2 * Q_mid * Q_mid;
        double total_loss = f * L1 * std::pow(std::abs(Q_mid), 1.75)
                          + f * L2 * std::pow(std::abs(Q_mid), 1.75)
                          + Kv_open * Q_mid * Q_mid;
        double H_pump2_q2 = A2 - B2 * Q_mid * Q_mid;
        double H_balance = h_tank + h_pump1 + H_pump2_q2 - h_out - total_loss;

        if (std::abs(H_balance) < 1e-6) break;
        if (H_balance > 0) Q_low = Q_mid;
        else Q_high = Q_mid;
        iter++;
    }
    return 0.5 * (Q_low + Q_high);
}

// Initialize steady-state H distribution for both pipes with correct Q0
void initSteadyState(double Q0, 
                     std::vector<double>& H1, std::vector<double>& H2) {
    int N1 = parameters_definition::N1;
    int N2 = parameters_definition::N2;
    double dx1 = parameters_definition::L1_Dx;
    double dx2 = parameters_definition::L2_Dx;
    double f = parameters_definition::F_coeff;

    double h_tank = 30.0;
    double h_pump1 = 550.0;
    double A2 = 373.0, B2 = 648.2;
    double h_out = 0.4e6 / (parameters_definition::density * parameters_definition::gravity);
    double Kv_open = 0.5;

    double dh_per_seg1 = f * dx1 * std::pow(std::abs(Q0), 1.75);
    double dh_per_seg2 = f * dx2 * std::pow(std::abs(Q0), 1.75);

    // Pipe 1: from tank + pump head, drop per segment
    H1[0] = h_tank + h_pump1;
    for (int i = 1; i <= N1; i++) {
        H1[i] = H1[i-1] - dh_per_seg1;
    }

    // Middle station: pump adds head
    double h_pump2 = A2 - B2 * Q0 * Q0;
    H2[0] = H1[N1] + h_pump2;

    // Pipe 2: drop per segment, should end at ~ h_out + Kv_open*Q0²
    for (int i = 1; i <= N2; i++) {
        H2[i] = H2[i-1] - dh_per_seg2;
    }
}

int main() {
    // 参数
    int N1 = parameters_definition::N1;  // 120
    int N2 = parameters_definition::N2;  // 80
    double Dt = parameters_definition::Dt;  // 1.0 s

    // 初始流量：通过能量平衡迭代求稳态流量（而非直接使用 1.5 m/s）
    double area = parameters_definition::area;
    double Q0 = findSteadyStateQ0(area);
    std::cout << "Q0 = " << Q0 << " m^3/s\n";
    std::cout << "Cw1 = " << parameters_definition::Cw1 << "\n";
    std::cout << "Cw2 = " << parameters_definition::Cw2 << "\n";
    std::cout << "density = " << parameters_definition::density << "\n";

    //  初始化
    PipelineState p1_prev(N1 + 1);
    PipelineState p2_prev(N2 + 1);
    PipelineState p1_next(N1 + 1);
    PipelineState p2_next(N2 + 1);

    // Q 初始均匀
    for (int i = 0; i <= N1; i++) p1_prev.Q[i] = Q0;
    for (int i = 0; i <= N2; i++) p2_prev.Q[i] = Q0;

    // H 初始稳态
    initSteadyState(Q0, p1_prev.H, p2_prev.H);

    //  输出文件
    // 时间线数据
    std::ofstream out("waterhammer_results.csv");
    out << "t,H1_0,Q1_0,H1_60,Q1_60,H1_120,Q1_120,H2_0,Q2_0,H2_40,Q2_40,H2_80,Q2_80,kv\n";
    out << 0 << ","
        << p1_prev.H[0] << "," << p1_prev.Q[0] << ","
        << p1_prev.H[N1/2] << "," << p1_prev.Q[N1/2] << ","
        << p1_prev.H[N1] << "," << p1_prev.Q[N1] << ","
        << p2_prev.H[0] << "," << p2_prev.Q[0] << ","
        << p2_prev.H[N2/2] << "," << p2_prev.Q[N2/2] << ","
        << p2_prev.H[N2] << "," << p2_prev.Q[N2] << ","
        << computeKv(0) << "\n";

    // 沿程分布快照
    std::ofstream prof("waterhammer_profile.csv");
    prof << "t,x_km,pipe,H,Q\n";
    // 初始时刻 (t=0) 全线输出
    for (int i = 0; i <= N1; i++) prof << 0 << "," << (i * parameters_definition::L1_Dx / 1000.0) << ",1," << p1_prev.H[i] << "," << p1_prev.Q[i] << "\n";
    for (int i = 0; i <= N2; i++) prof << 0 << "," << (130.0 + i * parameters_definition::L2_Dx / 1000.0) << ",2," << p2_prev.H[i] << "," << p2_prev.Q[i] << "\n";

    std::cout << "t\tH_end\tQ_end\tH_mid\tQ_mid\n";

    // 推进循环 (t = 1 ~ 2000s) 
    int total_time = 2000;  // seconds
    for (int t = 1; t <= total_time; t++) {
        double kv = computeKv((double)t);

        // 调用 MOC 步进
        MOC_solver::stepForward(p1_prev, p2_prev, p1_next, p2_next, (double)t, kv);

        // 交换：将 next 作为下一轮的 prev
        p1_prev = p1_next;
        p2_prev = p2_next;

        // 前100秒逐秒输出 + 之后每10秒输出
        bool output_now = (t <= 100 ? (t % 2 == 0) : (t % 10 == 0)) || (t == total_time);
        if (output_now) {
            out << t << ","
                << p1_prev.H[0] << "," << p1_prev.Q[0] << ","
                << p1_prev.H[N1/2] << "," << p1_prev.Q[N1/2] << ","
                << p1_prev.H[N1] << "," << p1_prev.Q[N1] << ","
                << p2_prev.H[0] << "," << p2_prev.Q[0] << ","
                << p2_prev.H[N2/2] << "," << p2_prev.Q[N2/2] << ","
                << p2_prev.H[N2] << "," << p2_prev.Q[N2] << ","
                << kv << "\n";
        }

        // 沿程分布：在特定时刻输出全线数据
        bool profile_now = (t == 10 || t == 50 || t == 100 || t == 200 || t == 500 || t == 1000 || t == 2000);
        if (profile_now) {
            for (int i = 0; i <= N1; i++) prof << t << "," << (i * parameters_definition::L1_Dx / 1000.0) << ",1," << p1_prev.H[i] << "," << p1_prev.Q[i] << "\n";
            for (int i = 0; i <= N2; i++) prof << t << "," << (130.0 + i * parameters_definition::L2_Dx / 1000.0) << ",2," << p2_prev.H[i] << "," << p2_prev.Q[i] << "\n";
        }

        // 每 10 秒输出到屏幕
        if (t % 10 == 0 || t == 1 || t == total_time) {
            std::cout << t << "\t"
                      << p2_prev.H[N2] << "\t" << p2_prev.Q[N2] << "\t"
                      << p1_prev.H[N1] << "\t" << p1_prev.Q[N1] << "\n";
        }
    }

    out.close();
    prof.close();
    std::cout << "\n===== 计算完成 =====" << std::endl;
    std::cout << "结果已保存至 waterhammer_results.csv" << std::endl;

    return 0;
}