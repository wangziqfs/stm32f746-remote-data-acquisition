/* 浏览器与Node共用的纯解析器；所有文件本地处理，不拼接独立快照。 */
(function (root, factory) {
    const api = factory();
    if (typeof module === 'object' && module.exports) module.exports = api;
    else root.ScopeFile = api;
})(globalThis, function () {
    'use strict';
    const header = ['time_us', 'CH1_mV', 'CH2_mV', 'D1', 'D2', 'D3'];
    // 支持Excel常见BOM、CRLF和引号字段，未闭合引号直接报错。
    function csvLine(line) {
        const cells = [];
        let s = '',
            quoted = false;
        for (let i = 0; i < line.length; i++) {
            const c = line[i];
            if (c === '"') {
                if (quoted && line[i + 1] === '"') {
                    s += '"';
                    i++;
                } else quoted = !quoted;
            } else if (c === ',' && !quoted) {
                cells.push(s.trim());
                s = '';
            } else s += c;
        }
        if (quoted) throw Error('CSV引号未闭合');
        cells.push(s.trim());
        return cells;
    }
    function parseCapture(text) {
        if (typeof text !== 'string' || text.length > 1048576)
            throw Error('请选择不超过1MB的单帧CSV');
        const meta = {},
            lines = text
                .replace(/^\ufeff/, '')
                .split(/\r?\n/)
                .filter((x) => x.trim());
        const content = [];
        for (const line of lines) {
            if (line.trimStart().startsWith('#')) {
                for (const m of line.matchAll(/([a-z_]+)=(\d+)/g)) meta[m[1]] = Number(m[2]);
            } else content.push(csvLine(line));
        }
        if (!content.length || content[0].join(',') !== header.join(','))
            throw Error('CSV表头不符，需要time_us、CH1_mV、CH2_mV、D1、D2、D3');
        if (content.length !== 51) throw Error('每份文件必须包含50个采样点，独立快照不能拼接');
        const rows = content.slice(1).map((cells, i) => {
            if (cells.length !== 6) throw Error(`第${i + 1}点列数错误`);
            return cells.map((s, ch) => {
                if (!s) {
                    if (!ch) throw Error('时间列不能为空');
                    return null;
                }
                const value = Number(s);
                if (!Number.isFinite(value)) throw Error(`第${i + 1}点含无效数字`);
                if (ch === 0 && (!Number.isInteger(value) || value < 0))
                    throw Error('时间必须是非负整数微秒');
                if (ch > 0 && ch < 3 && (value < 0 || value > 3300))
                    throw Error('模拟电压超出0～3300mV');
                if (ch >= 3 && value !== 0 && value !== 1) throw Error('数字通道只允许0或1');
                return value;
            });
        });
        let mask = 0;
        for (let ch = 1; ch < 6; ch++) {
            const count = rows.filter((r) => r[ch] !== null).length;
            if (count !== 0 && count !== 50) throw Error('通道不能缺少部分采样点');
            if (count) mask |= 1 << (ch - 1);
        }
        if (meta.mask !== undefined && meta.mask !== mask)
            throw Error('通道开关与数据不一致：关闭通道应留空');
        const dt = rows[1][0] - rows[0][0];
        if (rows[0][0] !== 0 || dt <= 0 || rows.some((r, i) => r[0] !== i * dt))
            throw Error('采样时间必须从0开始，严格等间隔递增');
        if (meta.sample_period_us !== undefined && meta.sample_period_us !== dt)
            throw Error('采样间隔与元数据不一致');
        if (meta.timebase_us !== undefined && meta.timebase_us !== dt * 50)
            throw Error('时间跨度与元数据不一致');
        if (meta.points !== undefined && meta.points !== 50) throw Error('元数据点数应为50');
        return { meta, rows, mask, periodUs: dt, spanUs: dt * 50 };
    }
    // 与板上规则一致，至少两个上升沿、每周期四点，明显不稳定时不强报频率。
    function frequency(edges, dt) {
        if (edges.length < 2) return null;
        const mean = (edges.at(-1) - edges[0]) / (edges.length - 1);
        if (mean < 4) return null;
        for (let i = 1; i < edges.length; i++)
            if (Math.abs(edges[i] - edges[i - 1] - mean) > mean / 4 + 1) return null;
        return Math.floor((1e9 * (edges.length - 1)) / ((edges.at(-1) - edges[0]) * dt)) / 1000;
    }
    function measure(data) {
        const analog = [0, 1].map((ch) => {
            if (!(data.mask & (1 << ch))) return null;
            const v = data.rows.map((r) => r[ch + 1]),
                min = Math.min(...v),
                max = Math.max(...v),
                vpp = max - min,
                edges = [];
            let armed = false,
                candidate = null;
            if (vpp >= 40) {
                const mid = min + Math.floor(vpp / 2),
                    h = Math.max(10, Math.floor(vpp / 10));
                for (let i = 0; i < v.length; i++) {
                    if (v[i] <= mid - h) {
                        armed = true;
                        candidate = null;
                    }
                    if (armed && i && v[i] >= mid && v[i - 1] < mid)
                        candidate = i - 1 + (mid - v[i - 1]) / (v[i] - v[i - 1]);
                    if (candidate !== null && v[i] < mid) candidate = null;
                    if (armed && candidate !== null && v[i] >= mid + h) {
                        edges.push(candidate);
                        armed = false;
                        candidate = null;
                    }
                }
            }
            return {
                minimumMv: min,
                maximumMv: max,
                vppMv: vpp,
                frequency: frequency(edges, data.periodUs),
            };
        });
        const digital = [0, 1, 2].map((ch) => {
            if (!(data.mask & (1 << (ch + 2)))) return null;
            const v = data.rows.map((r) => r[ch + 3]),
                edges = [],
                runs = [[], []];
            let last = null;
            for (let i = 1; i < v.length; i++) {
                if (v[i] === v[i - 1]) continue;
                if (v[i]) edges.push(i);
                if (last !== null) runs[v[i - 1]].push((i - last) * data.periodUs);
                last = i;
            }
            const avg = (a) => (a.length ? a.reduce((s, x) => s + x, 0) / a.length : null);
            return {
                frequency: frequency(edges, data.periodUs),
                highUs: avg(runs[1]),
                lowUs: avg(runs[0]),
            };
        });
        return { analog, digital };
    }
    // 临时BMP可能仅写了文件头，必须核对像素区长度，不能误报为完整图片。
    function validateBitmap(input) {
        const bytes =
            input instanceof ArrayBuffer
                ? new Uint8Array(input)
                : new Uint8Array(input.buffer, input.byteOffset, input.byteLength);
        if (bytes.byteLength < 54) throw Error('BMP文件不完整');
        const v = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength),
            width = v.getInt32(18, true),
            height = Math.abs(v.getInt32(22, true)),
            offset = v.getUint32(10, true);
        if (
            v.getUint16(0, true) !== 0x4d42 ||
            width !== 480 ||
            height !== 272 ||
            v.getUint16(28, true) !== 24 ||
            v.getUint32(30, true) !== 0 ||
            offset < 54
        )
            throw Error('仅接受480×272的24位未压缩BMP');
        if (
            v.getUint32(2, true) !== bytes.byteLength ||
            offset + Math.ceil((width * 3) / 4) * 4 * height > bytes.byteLength
        )
            throw Error('BMP像素长度不完整');
        return { width, height, bytes: bytes.byteLength };
    }
    return { parseCapture, measure, validateBitmap };
});
