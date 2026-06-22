# -*- coding: utf-8 -*-
"""
水击模拟结果图表生成器
读取 waterhammer_results.csv 和 waterhammer_profile.csv，
生成带 Chart.js 的交互式 HTML 图表。
"""
import csv
import json
import webbrowser
import os

def read_time_series(path):
    """读取时间线 CSV，返回 {列名: [值...]}"""
    with open(path, 'r', encoding='utf-8') as f:
        reader = csv.DictReader(f)
        cols = reader.fieldnames
        data = {c: [] for c in cols}
        for row in reader:
            for c in cols:
                data[c].append(float(row[c]))
    return data

def read_profile(path):
    """读取沿程分布 CSV，返回 {t: [(x,pipe,H,Q)]}"""
    snapshots = {}
    with open(path, 'r', encoding='utf-8') as f:
        reader = csv.DictReader(f)
        for row in reader:
            t = int(float(row['t']))
            if t not in snapshots:
                snapshots[t] = []
            snapshots[t].append((
                float(row['x_km']),
                int(row['pipe']),
                float(row['H']),
                float(row['Q'])
            ))
    return snapshots

def build_html(ts, prof):
    """生成完整 HTML 字符串"""
    # 准备时间线 JSON 数据
    ts_json = json.dumps(ts, ensure_ascii=False)
    # 准备沿程分布 JSON 数据
    prof_data = {}
    for t, items in prof.items():
        x, h, q = [], [], []
        for xi, pi, hi, qi in items:
            x.append(xi)
            h.append(hi)
            q.append(qi)
        prof_data[t] = {'x': x, 'H': h, 'Q': q}
    prof_json = json.dumps(prof_data, ensure_ascii=False)

    profile_ts = sorted(prof_data.keys())
    profile_t_labels = json.dumps(profile_ts)

    html = f'''<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>输油管道水击模拟结果</title>
<script src="https://cdn.jsdelivr.net/npm/chart.js@4.4.1/dist/chart.umd.min.js">
</script>
<style>
* {{ margin: 0; padding: 0; box-sizing: border-box; }}
body {{ 
    background: linear-gradient(135deg, #0f0f1a 0%, #1a1a2e 100%); 
    color: #e0e0e0; font-family: 'Segoe UI', 'Microsoft YaHei', sans-serif;
    min-height: 100vh; padding: 20px;
}}
h1 {{ text-align: center; padding: 20px 0; color: #64ffda; font-size: 28px; letter-spacing: 2px; }}
h2 {{ color: #a0d2ff; margin: 30px 0 10px 0; padding-left: 10px; border-left: 4px solid #64ffda; }}
.grid-2 {{ display: grid; grid-template-columns: 1fr 1fr; gap: 20px; }}
.grid-3 {{ display: grid; grid-template-columns: 1fr 1fr 1fr; gap: 20px; }}
.card {{
    background: rgba(255,255,255,0.04); border: 1px solid rgba(255,255,255,0.1);
    border-radius: 12px; padding: 16px; backdrop-filter: blur(8px);
}}
.card canvas {{ width: 100%; height: 340px; }}
.full-card {{
    background: rgba(255,255,255,0.04); border: 1px solid rgba(255,255,255,0.1);
    border-radius: 12px; padding: 16px; margin-top: 20px;
}}
.full-card canvas {{ width: 100%; height: 400px; }}
.section {{ margin-bottom: 10px; }}
button {{
    background: rgba(100,255,218,0.15); border: 1px solid #64ffda;
    color: #64ffda; padding: 6px 14px; border-radius: 6px; cursor: pointer;
    margin: 4px; font-size: 13px; transition: all 0.2s;
}}
button:hover {{ background: rgba(100,255,218,0.3); }}
button.active {{ background: #64ffda; color: #0f0f1a; font-weight: bold; }}
.button-group {{ text-align: center; margin: 10px 0; }}
</style>
</head>
<body>

<h1>🛢️ 输油管道水击分析与控制模拟结果</h1>

<div class="section">
    <h2>📈 关键节点水头 (H) 随时间变化</h2>
    <div class="grid-2">
        <div class="card"><canvas id="h_pipe1"></canvas></div>
        <div class="card"><canvas id="h_pipe2"></canvas></div>
    </div>
</div>

<div class="section">
    <h2>📊 关键节点流量 (Q) 随时间变化</h2>
    <div class="grid-2">
        <div class="card"><canvas id="q_pipe1"></canvas></div>
        <div class="card"><canvas id="q_pipe2"></canvas></div>
    </div>
</div>

<div class="section">
    <h2>🌊 沿程分布快照</h2>
    <div class="button-group" id="profile_btns"></div>
    <div class="grid-2">
        <div class="full-card"><canvas id="profile_h"></canvas></div>
        <div class="full-card"><canvas id="profile_q"></canvas></div>
    </div>
</div>

<script>
const TS = {ts_json};
const PROF = {prof_json};
const PROFILE_TS = {profile_t_labels};

// ==================== 通用 Chart.js 配置 ====================
const commonOptions = {{
    responsive: true,
    maintainAspectRatio: false,
    plugins: {{
        legend: {{ labels: {{ color: '#ccc', font: {{ size: 12 }} }} }},
    }},
    scales: {{
        x: {{
            ticks: {{ color: '#aaa' }},
            grid: {{ color: 'rgba(255,255,255,0.06)' }},
            title: {{ display: true, color: '#ccc' }}
        }},
        y: {{
            ticks: {{ color: '#aaa' }},
            grid: {{ color: 'rgba(255,255,255,0.06)' }},
            title: {{ display: true, color: '#ccc' }}
        }}
    }}
}};

// ==================== 水头时间线 ====================
(function() {{
    const ctx1 = document.getElementById('h_pipe1');
    const ctx2 = document.getElementById('h_pipe2');

    let tArr = TS.t, h1_0 = TS.H1_0, h1_60 = TS.H1_60, h1_120 = TS.H1_120;
    let h2_0 = TS.H2_0, h2_40 = TS.H2_40, h2_80 = TS.H2_80;

    function makeOpt(title, xlabel, ylabel) {{
        let opt = JSON.parse(JSON.stringify(commonOptions));
        opt.scales.x.title.text = xlabel;
        opt.scales.y.title.text = ylabel;
        opt.plugins.title = {{ display: true, text: title, color: '#64ffda', font: {{ size: 14 }} }};
        return opt;
    }}

    new Chart(ctx1, {{
        type: 'line',
        data: {{
            labels: tArr,
            datasets: [
                {{ label: '首站出口 (x=0 km)', data: h1_0, borderColor: '#ff6b6b', borderWidth: 1.5, pointRadius: 0, tension: 0.1 }},
                {{ label: '管道1中点 (x=65 km)', data: h1_60, borderColor: '#ffd93d', borderWidth: 1.5, pointRadius: 0, tension: 0.1 }},
                {{ label: '中间站入口 (x=130 km)', data: h1_120, borderColor: '#6bcb77', borderWidth: 1.5, pointRadius: 0, tension: 0.1 }},
            ]
        }},
        options: makeOpt('管道1 水头 H (m)', '时间 t (s)', '水头 H (m)')
    }});

    new Chart(ctx2, {{
        type: 'line',
        data: {{
            labels: tArr,
            datasets: [
                {{ label: '中间站出口 (x=130 km)', data: h2_0, borderColor: '#4d96ff', borderWidth: 1.5, pointRadius: 0, tension: 0.1 }},
                {{ label: '管道2中点 (x=174 km)', data: h2_40, borderColor: '#ff922b', borderWidth: 1.5, pointRadius: 0, tension: 0.1 }},
                {{ label: '末站 (x=218 km)', data: h2_80, borderColor: '#ff6b6b', borderWidth: 2.0, pointRadius: 0, tension: 0.1 }},
            ]
        }},
        options: makeOpt('管道2 水头 H (m)', '时间 t (s)', '水头 H (m)')
    }});
}})();

// ==================== 流量时间线 ====================
(function() {{
    const ctx1 = document.getElementById('q_pipe1');
    const ctx2 = document.getElementById('q_pipe2');

    let tArr = TS.t, q1_0 = TS.Q1_0, q1_60 = TS.Q1_60, q1_120 = TS.Q1_120;
    let q2_0 = TS.Q2_0, q2_40 = TS.Q2_40, q2_80 = TS.Q2_80;

    function makeOpt(title, xlabel, ylabel) {{
        let opt = JSON.parse(JSON.stringify(commonOptions));
        opt.scales.x.title.text = xlabel;
        opt.scales.y.title.text = ylabel;
        opt.plugins.title = {{ display: true, text: title, color: '#64ffda', font: {{ size: 14 }} }};
        return opt;
    }}

    new Chart(ctx1, {{
        type: 'line',
        data: {{
            labels: tArr,
            datasets: [
                {{ label: '首站出口流量', data: q1_0, borderColor: '#ff6b6b', borderWidth: 1.5, pointRadius: 0, tension: 0.1 }},
                {{ label: '管道1中点流量', data: q1_60, borderColor: '#ffd93d', borderWidth: 1.5, pointRadius: 0, tension: 0.1 }},
                {{ label: '中间站入口流量', data: q1_120, borderColor: '#6bcb77', borderWidth: 1.5, pointRadius: 0, tension: 0.1 }},
            ]
        }},
        options: makeOpt('管道1 流量 Q (m³/s)', '时间 t (s)', '流量 Q (m³/s)')
    }});

    new Chart(ctx2, {{
        type: 'line',
        data: {{
            labels: tArr,
            datasets: [
                {{ label: '中间站出口流量', data: q2_0, borderColor: '#4d96ff', borderWidth: 1.5, pointRadius: 0, tension: 0.1 }},
                {{ label: '管道2中点流量', data: q2_40, borderColor: '#ff922b', borderWidth: 1.5, pointRadius: 0, tension: 0.1 }},
                {{ label: '末站流量', data: q2_80, borderColor: '#ff6b6b', borderWidth: 2.0, pointRadius: 0, tension: 0.1 }},
            ]
        }},
        options: makeOpt('管道2 流量 Q (m³/s)', '时间 t (s)', '流量 Q (m³/s)')
    }});
}})();

// ==================== 沿程分布快照 ====================
(function() {{
    const btnGroup = document.getElementById('profile_btns');
    const ctxH = document.getElementById('profile_h').getContext('2d');
    const ctxQ = document.getElementById('profile_q').getContext('2d');

    let charts = {{}};

    function makeProfileOpt(title, xlabel, ylabel) {{
        let opt = JSON.parse(JSON.stringify(commonOptions));
        opt.scales.x.title.text = xlabel;
        opt.scales.y.title.text = ylabel;
        opt.plugins.title = {{ display: true, text: title, color: '#64ffda', font: {{ size: 14 }} }};
        return opt;
    }}

    // 按钮
    let activeT = PROFILE_TS[0];
    PROFILE_TS.forEach(t => {{
        let btn = document.createElement('button');
        btn.textContent = 't = ' + t + ' s';
        if (t === activeT) btn.classList.add('active');
        btn.onclick = () => {{
            document.querySelectorAll('#profile_btns button').forEach(b => b.classList.remove('active'));
            btn.classList.add('active');
            activeT = t;
            updateProfiles();
        }};
        btnGroup.appendChild(btn);
    }});

    function updateProfiles() {{
        let data = PROF[activeT];
        if (!data) return;

        // 用管道分隔标记找分界点
        let colors = [
            '#ff6b6b', '#ffd93d', '#6bcb77', '#4d96ff', '#ff922b',
            '#c084fc', '#f472b6', '#22d3ee'
        ];

        // 水头沿程
        if (charts.h) charts.h.destroy();
        charts.h = new Chart(ctxH, {{
            type: 'line',
            data: {{
                labels: data.x,
                datasets: [{{
                    label: '水头 H (m)  @ t=' + activeT + ' s',
                    data: data.H,
                    borderColor: '#64ffda',
                    backgroundColor: 'rgba(100,255,218,0.1)',
                    borderWidth: 2,
                    pointRadius: 0,
                    tension: 0.2,
                    fill: true,
                }}]
            }},
            options: makeProfileOpt('沿程水头分布', '距离 x (km)', '水头 H (m)')
        }});

        // 流量沿程
        if (charts.q) charts.q.destroy();
        charts.q = new Chart(ctxQ, {{
            type: 'line',
            data: {{
                labels: data.x,
                datasets: [{{
                    label: '流量 Q (m³/s)  @ t=' + activeT + ' s',
                    data: data.Q,
                    borderColor: '#ff922b',
                    backgroundColor: 'rgba(255,146,43,0.1)',
                    borderWidth: 2,
                    pointRadius: 0,
                    tension: 0.2,
                    fill: true,
                }}]
            }},
            options: makeProfileOpt('沿程流量分布', '距离 x (km)', '流量 Q (m³/s)')
        }});
    }}

    updateProfiles();
}})();
</script>

</body>
</html>'''
    return html

def main():
    base_dir = os.path.dirname(os.path.abspath(__file__))
    ts_path = os.path.join(base_dir, 'waterhammer_results.csv')
    prof_path = os.path.join(base_dir, 'waterhammer_profile.csv')
    out_path = os.path.join(base_dir, 'waterhammer_charts.html')

    print("读取数据...")
    ts = read_time_series(ts_path)
    if os.path.exists(prof_path):
        prof = read_profile(prof_path)
    else:
        prof = {}
        print("警告: waterhammer_profile.csv 未找到，将跳过沿程分布图")

    print(f"时间序列数据: {len(ts['t'])} 个时间点")
    print(f"沿程分布快照: {len(prof)} 个时刻")

    html = build_html(ts, prof)

    with open(out_path, 'w', encoding='utf-8') as f:
        f.write(html)

    print(f"\n图表已生成: {out_path}")
    print("正在用浏览器打开...")

    webbrowser.open('file:///' + out_path.replace('\\', '/'))

if __name__ == '__main__':
    main()