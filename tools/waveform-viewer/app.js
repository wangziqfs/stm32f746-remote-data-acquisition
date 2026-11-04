/* 离线页面只读取用户选择的文件，不发起网络请求，不连接采集核心通路。 */
'use strict';
const $ = (id) => document.getElementById(id),
    names = ['CH1', 'CH2', 'D1', 'D2', 'D3'],
    colors = ['#ffdb65', '#58dcf0', '#74df9c', '#ed8ce9', '#ffae64'];
const records = [],
    images = new Map(),
    enabled = names.map(() => true);
let current = null,
    view = [0, 1],
    cursors = [],
    cursorNext = 0,
    imageUrl = null;
function format(v, unit, d = 2) {
    return v === null || v === undefined ? '—' : `${v.toFixed(d)} ${unit}`;
}
function freq(v) {
    return v === null ? '—' : v >= 1000 ? format(v / 1000, 'kHz') : format(v, 'Hz');
}
function message(text, error = false) {
    $('message').textContent = text;
    $('message').classList.toggle('error', error);
}
// 导入多个文件时逐个验证，错误文件不覆盖已经正常打开的记录。
async function loadFiles(files) {
    let added = 0;
    const errors = [];
    for (const f of files) {
        try {
            const lower = f.name.toLowerCase();
            if (/^t\d{7}\.(csv|bmp)$/.test(lower))
                throw Error('临时文件尚未完成保存，请选择S开头的完成文件');
            if (lower.endsWith('.csv')) {
                const data = ScopeFile.parseCapture(await f.text());
                records.push({
                    name: f.name,
                    key: lower.slice(0, -4),
                    data,
                    metrics: ScopeFile.measure(data),
                });
                added++;
            } else if (lower.endsWith('.bmp')) {
                const b = await f.arrayBuffer();
                ScopeFile.validateBitmap(b);
                images.set(lower.slice(0, -4), f);
            } else throw Error('请选择CSV或BMP');
        } catch (e) {
            errors.push(`${f.name}：${e.message}`);
        }
    }
    if (added) {
        $('captures').replaceChildren(...records.map((r, i) => new Option(r.name, String(i))));
        $('captures').disabled = false;
        $('captures').value = String(records.length - 1);
        selectRecord(records.length - 1);
    } else if (current) showImage();
    message(
        errors.length
            ? errors.join('；')
            : `已打开${records.length}组采样记录。CSV和BMP按文件名编号配对。`,
        !!errors.length,
    );
}
function selectRecord(i) {
    current = records[i];
    view = [0, current.data.spanUs];
    cursors = [];
    cursorNext = 0;
    const d = current.data;
    $('filename').textContent = current.name;
    $('captureId').textContent = d.meta.capture_id ?? '未记录';
    $('span').textContent = format(d.spanUs / 1000, 'ms');
    $('interval').textContent = format(d.periodUs, 'μs', 0);
    $('points').textContent = '50';
    $('resolution').textContent = `实际采样间隔 ${d.periodUs} μs`;
    [...$('channels').querySelectorAll('input')].forEach((input, ch) => {
        input.disabled = !(d.mask & (1 << ch));
        input.checked = !!(d.mask & (1 << ch));
        enabled[ch] = input.checked;
    });
    renderMeasures();
    showImage();
    draw();
}
function showImage() {
    if (imageUrl) {
        URL.revokeObjectURL(imageUrl);
        imageUrl = null;
    }
    const f = current && images.get(current.key);
    $('bmp').hidden = !f;
    $('bmpEmpty').hidden = !!f;
    $('bmpStatus').textContent = f ? f.name : '尚未选择对应BMP';
    if (f) {
        imageUrl = URL.createObjectURL(f);
        $('bmp').src = imageUrl;
    } else $('bmp').removeAttribute('src');
}
function renderMeasures() {
    const m = current.metrics;
    $('analogMeasures').replaceChildren();
    m.analog.forEach((a, ch) => {
        const div = document.createElement('div');
        div.className = 'measure';
        const title = document.createElement('strong');
        title.textContent = names[ch];
        title.style.color = colors[ch];
        div.append(title);
        const value = document.createElement('b');
        value.textContent = a ? freq(a.frequency) : '通道关闭';
        div.append(value);
        if (a) {
            const text = document.createElement('span');
            text.textContent = `Vpp ${(a.vppMv / 1000).toFixed(3)} V`;
            div.append(text);
            const small = document.createElement('small');
            small.textContent = `最小 ${(a.minimumMv / 1000).toFixed(3)} V　最大 ${(a.maximumMv / 1000).toFixed(3)} V`;
            div.append(small);
        }
        $('analogMeasures').append(div);
    });
    $('digitalMeasures').replaceChildren();
    m.digital.forEach((d, i) => {
        const row = document.createElement('tr');
        [
            names[i + 2],
            d ? freq(d.frequency) : '关闭',
            d ? format(d.highUs, 'μs', 1) : '—',
            d ? format(d.lowUs, 'μs', 1) : '—',
        ].forEach((text, n) => {
            const td = document.createElement('td');
            td.textContent = text;
            if (!n) td.style.color = colors[i + 2];
            row.append(td);
        });
        $('digitalMeasures').append(row);
    });
}
// 两幅画布共享唯一时间窗口；最后一个点仍位于49个间隔处，不拉伸到第50个间隔。
function geometry(canvas) {
    const width = canvas.clientWidth,
        height = canvas.clientHeight;
    return {
        width,
        height,
        left: 48,
        right: 14,
        top: 18,
        bottom: 29,
        plotW: width - 62,
        plotH: height - 47,
    };
}
function drawCanvas(canvas, digital) {
    const g = geometry(canvas),
        ratio = devicePixelRatio || 1;
    canvas.width = Math.round(g.width * ratio);
    canvas.height = Math.round(g.height * ratio);
    const ctx = canvas.getContext('2d');
    ctx.scale(ratio, ratio);
    ctx.clearRect(0, 0, g.width, g.height);
    ctx.font = '11px Segoe UI, Microsoft YaHei';
    ctx.fillStyle = '#879bb8';
    ctx.strokeStyle = '#253248';
    ctx.lineWidth = 1;
    let ymin = 0,
        ymax = 3.3;
    if (current && !digital && $('scale').value === 'auto') {
        const all = current.data.rows.flatMap((r) =>
            [0, 1].filter((ch) => enabled[ch] && r[ch + 1] !== null).map((ch) => r[ch + 1] / 1000),
        );
        if (all.length) {
            ymin = Math.min(...all);
            ymax = Math.max(...all);
            const padding = Math.max(0.03, (ymax - ymin) * 0.15);
            ymin = Math.max(0, ymin - padding);
            ymax = Math.min(3.3, ymax + padding);
        }
    }
    const x = (t) => g.left + ((t - view[0]) / (view[1] - view[0])) * g.plotW,
        y = (v) => g.top + ((ymax - v) / (ymax - ymin)) * g.plotH;
    for (let i = 0; i <= 5; i++) {
        const px = g.left + (i * g.plotW) / 5;
        ctx.beginPath();
        ctx.moveTo(px, g.top);
        ctx.lineTo(px, g.top + g.plotH);
        ctx.stroke();
        ctx.textAlign = 'center';
        const t = view[0] + (i * (view[1] - view[0])) / 5;
        ctx.fillText(
            (t / 1000).toFixed(current && current.data.spanUs <= 1000 ? 2 : 1) +
                (i === 0 ? ' ms' : ''),
            px,
            g.height - 7,
        );
    }
    if (!digital) {
        for (let i = 0; i <= 3; i++) {
            const py = g.top + (i * g.plotH) / 3;
            ctx.beginPath();
            ctx.moveTo(g.left, py);
            ctx.lineTo(g.left + g.plotW, py);
            ctx.stroke();
            ctx.textAlign = 'right';
            ctx.fillText((ymax - (i * (ymax - ymin)) / 3).toFixed(2), g.left - 8, py + 4);
        }
    } else
        for (let lane = 0; lane < 3; lane++) {
            const py = g.top + ((lane + 0.5) * g.plotH) / 3;
            ctx.textAlign = 'right';
            ctx.fillStyle = colors[lane + 2];
            ctx.fillText(names[lane + 2], g.left - 10, py + 4);
        }
    ctx.fillStyle = '#879bb8';
    ctx.textAlign = 'right'; /* 时间单位随最左刻度标注，避免与右端刻度重叠。 */
    ctx.save();
    ctx.beginPath();
    ctx.rect(g.left, g.top, g.plotW, g.plotH);
    ctx.clip();
    if (current) {
        for (let ch = digital ? 2 : 0; ch < (digital ? 5 : 2); ch++) {
            if (!enabled[ch] || !(current.data.mask & (1 << ch))) continue;
            ctx.strokeStyle = colors[ch];
            ctx.lineWidth = 1.8;
            ctx.beginPath();
            let previous = null;
            current.data.rows.forEach((r, i) => {
                const px = x(r[0]);
                const py = digital
                    ? g.top + ((ch - 2 + 0.8 - r[ch + 1] * 0.6) * g.plotH) / 3
                    : y(r[ch + 1] / 1000);
                if (!i) ctx.moveTo(px, py);
                else {
                    if (digital) ctx.lineTo(px, previous);
                    ctx.lineTo(px, py);
                }
                previous = py;
            });
            ctx.stroke();
        }
        cursors.forEach((idx, i) => {
            const px = x(current.data.rows[idx][0]);
            ctx.setLineDash([4, 4]);
            ctx.strokeStyle = i ? '#b9a0ff' : '#a9f0d7';
            ctx.lineWidth = 1;
            ctx.beginPath();
            ctx.moveTo(px, g.top);
            ctx.lineTo(px, g.top + g.plotH);
            ctx.stroke();
            ctx.setLineDash([]);
            ctx.fillStyle = ctx.strokeStyle;
            ctx.textAlign = 'left';
            ctx.fillText(i ? 'B' : 'A', px + 4, g.top + 12);
        });
    } else {
        ctx.fillStyle = '#668099';
        ctx.textAlign = 'center';
        ctx.fillText('打开CSV后显示真实采样波形', g.left + g.plotW / 2, g.top + g.plotH / 2);
    }
    ctx.restore();
}
function draw() {
    drawCanvas($('analog'), false);
    drawCanvas($('digital'), true);
    if (!current || !cursors.length) {
        $('cursorReadout').textContent = '尚未放置光标';
        return;
    }
    const rows = current.data.rows,
        text = cursors.map(
            (i, n) => `${n ? 'B' : 'A'}：${(rows[i][0] / 1000).toFixed(3)} ms　点${i}`,
        );
    if (cursors.length === 2) {
        const a = rows[cursors[0]],
            b = rows[cursors[1]];
        text.push(`Δt：${Math.abs(b[0] - a[0]).toFixed(0)} μs`);
        for (let ch = 0; ch < 2; ch++)
            if (a[ch + 1] !== null)
                text.push(`${names[ch]} ΔV：${((b[ch + 1] - a[ch + 1]) / 1000).toFixed(3)} V`);
    }
    $('cursorReadout').textContent = text.join('\n');
}
function zoom(factor, anchor) {
    if (!current) return;
    const span = current.data.spanUs,
        old = view[1] - view[0],
        width = Math.max(current.data.periodUs * 4, Math.min(span, old * factor));
    anchor = anchor ?? (view[0] + view[1]) / 2;
    const fraction = (anchor - view[0]) / old;
    let left = anchor - width * fraction;
    left = Math.max(0, Math.min(span - width, left));
    view = [left, left + width];
    draw();
}
// 拖动和光标点击分开识别；两个图的任何平移/缩放会同步更新另一图。
for (const canvas of [$('analog'), $('digital')]) {
    let down = null;
    canvas.addEventListener('pointerdown', (e) => {
        if (!current) return;
        down = { x: e.clientX, start: [...view], moved: false };
        canvas.setPointerCapture(e.pointerId);
    });
    canvas.addEventListener('pointermove', (e) => {
        if (!down) return;
        const dx = e.clientX - down.x;
        if (Math.abs(dx) > 4) down.moved = true;
        if (down.moved) {
            const width = down.start[1] - down.start[0],
                left = down.start[0] - (dx / geometry(canvas).plotW) * width;
            view = [Math.max(0, Math.min(current.data.spanUs - width, left)), 0];
            view[1] = view[0] + width;
            draw();
        }
    });
    canvas.addEventListener('pointerup', (e) => {
        if (!down) return;
        if (!down.moved) {
            const g = geometry(canvas),
                px = e.clientX - canvas.getBoundingClientRect().left,
                t = view[0] + ((px - g.left) / g.plotW) * (view[1] - view[0]),
                idx = Math.max(0, Math.min(49, Math.round(t / current.data.periodUs)));
            cursors[cursorNext] = idx;
            cursorNext = 1 - cursorNext;
            draw();
        }
        down = null;
    });
    canvas.addEventListener('pointercancel', () => (down = null));
    canvas.addEventListener(
        'wheel',
        (e) => {
            if (!current) return;
            e.preventDefault();
            const g = geometry(canvas),
                px = e.clientX - canvas.getBoundingClientRect().left;
            zoom(
                e.deltaY > 0 ? 1.25 : 0.8,
                view[0] + ((px - g.left) / g.plotW) * (view[1] - view[0]),
            );
        },
        { passive: false },
    );
}
names.forEach((name, ch) => {
    const label = document.createElement('label'),
        input = document.createElement('input');
    input.type = 'checkbox';
    input.checked = true;
    input.disabled = true;
    label.style.color = colors[ch];
    label.append(input, document.createTextNode(name));
    input.onchange = () => {
        enabled[ch] = input.checked;
        draw();
    };
    $('channels').append(label);
});
$('files').onchange = (e) => loadFiles(e.target.files);
$('captures').onchange = (e) => selectRecord(Number(e.target.value));
$('scale').onchange = draw;
$('zoomIn').onclick = () => zoom(0.5);
$('zoomOut').onclick = () => zoom(2);
$('fit').onclick = () => {
    if (current) {
        view = [0, current.data.spanUs];
        draw();
    }
};
$('clearCursors').onclick = () => {
    cursors = [];
    cursorNext = 0;
    draw();
};
for (const event of ['dragenter', 'dragover'])
    $('drop').addEventListener(event, (e) => {
        e.preventDefault();
        $('drop').classList.add('drag');
    });
$('drop').addEventListener('dragleave', () => $('drop').classList.remove('drag'));
$('drop').addEventListener('drop', (e) => {
    e.preventDefault();
    $('drop').classList.remove('drag');
    loadFiles(e.dataTransfer.files);
});
new ResizeObserver(draw).observe($('analog'));
draw();
