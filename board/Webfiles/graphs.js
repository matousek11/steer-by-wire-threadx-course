/*
 * Live graphs of the control loop, data from GET /data?since=N (see telemetry.h).
 *
 * Response: little-endian int32 array = seq of the first sample, then
 * (actual_deg, requested_deg, pwm_permille) per sample. Samples follow each
 * other without gaps, sample seq s was taken at s * 5 ms of the board time.
 */
(function () {
    'use strict';

    var POLL_PERIOD_MS = 100;
    var SAMPLE_PERIOD_S = 0.005; // TELEMETRY_SAMPLE_PERIOD_MS
    var WINDOW_SAMPLES = 2048; // TELEMETRY_BUFFER_SIZE

    var COLOR_ACTUAL = '#257de0';
    var COLOR_REQUESTED = '#f47230';
    var COLOR_PWM = '#00b894';

    var lastSeq = 0; // seq of the newest sample we have, 0 = none

    var actual = [];
    var requested = [];
    var pwm = [];

    var statusEl = document.getElementById('graphs-status');

    var common = {
        // Same left margin, so the time axes of both charts line up.
        chart: { animation: false, spacingTop: 8, marginLeft: 70 },
        credits: { enabled: false },
        accessibility: { enabled: false },
        title: { text: null },
        // Newest sample always at the right edge (0 s), older ones flow to the left.
        xAxis: {
            title: { text: 'Time before the newest sample [s]' },
            min: -WINDOW_SAMPLES * SAMPLE_PERIOD_S,
            max: 0,
            crosshair: { color: '#c8c8c8' },
            lineColor: '#c8c8c8',
            tickColor: '#c8c8c8'
        },
        tooltip: { shared: true, animation: false, headerFormat: '<b>{point.key:.3f} s</b><br>' },
        plotOptions: {
            series: {
                animation: false,
                lineWidth: 2,
                marker: { enabled: false },
                states: { hover: { lineWidthPlus: 0 } }
            }
        }
    };

    var positionChart = Highcharts.chart('graph-position', Highcharts.merge(common, {
        yAxis: { title: { text: 'Position [°]' }, gridLineColor: '#ececec' },
        tooltip: { valueSuffix: ' °' },
        legend: { align: 'left', verticalAlign: 'top' },
        series: [
            { name: 'Actual motor position', color: COLOR_ACTUAL, data: [] },
            { name: 'Requested position (reference motor)', color: COLOR_REQUESTED, data: [] }
        ]
    }));

    var pwmChart = Highcharts.chart('graph-pwm', Highcharts.merge(common, {
        yAxis: {
            title: { text: 'PWM [%]' },
            min: -100,
            max: 100,
            tickInterval: 50,
            gridLineColor: '#ececec',
            plotLines: [{ value: 0, color: '#9c9c9c', width: 1 }]
        },
        tooltip: { valueSuffix: ' %', valueDecimals: 1 },
        legend: { enabled: false },
        series: [{ name: 'PWM duty cycle', color: COLOR_PWM, data: [] }]
    }));

    function setStatus(text, isError) {
        statusEl.textContent = text;
        statusEl.className = isError ? 'status status-error' : 'status';
    }

    // Adds one /data response, d = Int32Array.
    function addSamples(d) {
        var first = d[0];
        var count = (d.length - 1) / 3;
        var i;
        var seq;

        /* Not continuing our data (board restarted, or we paused for longer
           than the window): the board sent its whole window, start over. */
        if (first !== lastSeq + 1) {
            actual = [];
            requested = [];
            pwm = [];
        }

        for (i = 0; i < count; i++) {
            seq = first + i;
            actual.push([seq, d[1 + 3 * i]]);
            requested.push([seq, d[2 + 3 * i]]);
            pwm.push([seq, d[3 + 3 * i] / 10]);
        }

        // remove oldest data and keep the newest
        if (actual.length > WINDOW_SAMPLES) {
            actual.splice(0, actual.length - WINDOW_SAMPLES);
            requested.splice(0, requested.length - WINDOW_SAMPLES);
            pwm.splice(0, pwm.length - WINDOW_SAMPLES);
        }

        lastSeq = first + count - 1;
    }

    // [seq, value] -> [seconds relative to the newest sample, value], a new array for Highcharts.
    function toRelativeTime(samples) {
        return samples.map(function (p) {
            return [(p[0] - lastSeq) * SAMPLE_PERIOD_S, p[1]];
        });
    }

    function redraw() {
        positionChart.series[0].setData(toRelativeTime(actual), false, false, false);
        positionChart.series[1].setData(toRelativeTime(requested), false, false, false);
        pwmChart.series[0].setData(toRelativeTime(pwm), false, false, false);

        positionChart.redraw();
        pwmChart.redraw();
    }

    function poll() {
        fetch('data?since=' + lastSeq, { cache: 'no-store' })
            .then(function (res) {
                if (!res.ok) {
                    throw new Error('HTTP ' + res.status);
                }
                return res.arrayBuffer();
            })
            .then(function (buffer) {
                var before = lastSeq;
                addSamples(new Int32Array(buffer));
                if (lastSeq !== before) {
                    redraw();
                }
                setStatus('Live data, last sample at ' + (lastSeq * SAMPLE_PERIOD_S).toFixed(2) + ' s', false);
            })
            .catch(function (err) {
                setStatus('Board is not responding (' + err.message + '), retrying…', true);
            })
            .then(function () {
                /* Next request only after this one finished, so they never overlap. */
                setTimeout(poll, POLL_PERIOD_MS);
            });
    }

    poll();
}());
