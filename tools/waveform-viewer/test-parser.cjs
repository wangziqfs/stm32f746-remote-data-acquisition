// 解析器必须接受板子真实文件，并拒绝缺行、错误时间轴和通道状态不一致。
const assert = require('node:assert/strict'),
    fs = require('node:fs');
const { parseCapture, measure, validateBitmap } = require('./parser.js');
const source = fs.readFileSync(
    require('node:path').join(__dirname, '示例文件/S0000007.CSV'),
    'utf8',
);
const d = parseCapture(source);
assert.equal(d.rows.length, 50);
assert.equal(d.periodUs, 20);
assert.equal(d.spanUs, 1000);
assert.equal(d.mask, 31);
const m = measure(d);
assert.equal(m.digital[0].frequency, 5000);
assert.equal(m.digital[0].highUs, 100);
assert.equal(m.digital[2].lowUs, 100);
assert.throws(() => parseCapture(source.split('\n').slice(0, -2).join('\n')), /50|点数/);
assert.throws(
    () => parseCapture(source.replace('sample_period_us=20', 'sample_period_us=21')),
    /间隔/,
);
assert.throws(() => parseCapture(source.replace('mask=31', 'mask=2')), /关闭|通道/);
assert.throws(() => parseCapture(source.replace('time_us,', 'time_ms,')), /表头/);
const off =
    '# capture_id=4,timebase_us=10000,sample_period_us=200,mask=2,points=50\r\ntime_us,CH1_mV,CH2_mV,D1,D2,D3\r\n' +
    Array.from({ length: 50 }, (_, i) => `${i * 200},,1250,,,`).join('\r\n');
assert.equal(parseCapture('\ufeff' + off).mask, 2);
assert.equal(measure(parseCapture(off)).analog[1].frequency, null);
assert.throws(() => parseCapture(off.replace('200,,', '201,,')), /间隔|时间/);
// 断电/写失败可能留下BMP临时文件，不能把只有文件头的图片当作完整截图。
const bitmap = fs.readFileSync(require('node:path').join(__dirname, '示例文件/S0000007.BMP'));
assert.equal(validateBitmap(bitmap).width, 480);
assert.throws(() => validateBitmap(bitmap.subarray(0, 1000)), /完整|长度/);
console.log(
    'PASS viewer parser: real file, frequency/pulses, BOM, disabled/constant channels and malformed-file rejection',
);
