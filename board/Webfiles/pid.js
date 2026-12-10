/*
 * PID gains form, talks to /pid ep on the board (see pid_params.h):
 *   GET  /pid                     -> current gains
 *   POST /pid?kp=..&ki=..&kd=..   -> sets all three at once, 400 when invalid
 * Every answer (also 400) carries the gains the board holds: three
 * little-endian float32 (kp, ki, kd). The form always shows them, never
 * just what was typed.
 */
(function () {
    'use strict';

    var LOAD_RETRY_MS = 2000;

    var form = document.getElementById('pid-form');
    var button = form.querySelector('button');
    var inputs = [
        document.getElementById('pid-kp'),
        document.getElementById('pid-ki'),
        document.getElementById('pid-kd')
    ];
    var statusEl = document.getElementById('pid-status');

    function setStatus(text, isError) {
        statusEl.textContent = text;
        statusEl.className = isError ? 'status status-error' : 'status';
    }

    /* The board keeps gains rounded to 3 decimal places. */
    function format(value) {
        return value.toFixed(3);
    }

    /* Sends the request, shows the gains the board answered with and returns them as text. */
    function request(method, query) {
        return fetch('pid' + query, { method: method, cache: 'no-store' }).then(function (res) {
            if (res.status !== 200 && res.status !== 400) {
                throw new Error('HTTP ' + res.status);
            }
            return res.arrayBuffer().then(function (buffer) {
                var gains = new Float32Array(buffer);
                var i;
                var text;

                for (i = 0; i < inputs.length; i++) {
                    inputs[i].value = format(gains[i]);
                }
                text = 'Kp = ' + format(gains[0]) + ', Ki = ' + format(gains[1]) + ', Kd = ' + format(gains[2]);

                if (res.status === 400) {
                    throw new Error('the board rejected the values, they must be numbers ≥ 0; the board keeps ' + text);
                }
                return text;
            });
        });
    }

    function load() {
        request('GET', '')
            .then(function (text) {
                setStatus('Current values on the board: ' + text, false);
            })
            .catch(function (err) {
                setStatus('Could not load the parameters (' + err.message + '), retrying…', true);
                setTimeout(load, LOAD_RETRY_MS);
            });
    }

    form.addEventListener('submit', function (event) {
        var query = '?kp=' + encodeURIComponent(inputs[0].value)
            + '&ki=' + encodeURIComponent(inputs[1].value)
            + '&kd=' + encodeURIComponent(inputs[2].value);

        event.preventDefault();
        button.disabled = true;
        setStatus('Sending…', false);

        request('POST', query)
            .then(function (text) {
                setStatus('Board confirmed: ' + text, false);
            })
            .catch(function (err) {
                setStatus('Setting failed (' + err.message + ').', true);
            })
            .then(function () {
                button.disabled = false;
            });
    });

    load();
}());
