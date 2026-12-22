'use strict';
const $ = id => document.getElementById(id);
let csrf = '', timer = 0, current = '';

// All device text goes through textContent; nothing is ever parsed as HTML.
function h(tag, props = {}, ...kids) {
  const e = document.createElement(tag);
  for (const [k, v] of Object.entries(props)) {
    if (k.startsWith('on')) e.addEventListener(k.slice(2), v);
    else if (k in e && k !== 'list') e[k] = v;
    else e.setAttribute(k, v);
  }
  e.append(...kids.flat().filter(x => x !== null && x !== undefined && x !== false));
  return e;
}
function toast(text) {
  $('toast').textContent = text;
  $('toast').classList.add('on');
  clearTimeout(toast.t);
  toast.t = setTimeout(() => $('toast').classList.remove('on'), 3500);
}
async function api(method, path, body) {
  const r = await fetch('/api' + path, {
    method, headers: { 'X-CSRF-Token': csrf || 'login', ...(body ? { 'Content-Type': 'application/json' } : {}) },
    body: body ? JSON.stringify(body) : undefined
  });
  const data = await r.json().catch(() => ({}));
  if (r.status === 401 && path !== '/login') showLogin();
  if (!r.ok) throw new Error(data.error || 'Request failed (' + r.status + ')');
  return data;
}
async function act(method, path, body, done) {
  try { await api(method, path, body); if (done) toast(done); return true; }
  catch (e) { toast(e.message); return false; }
}
const button = (text, fn) => h('button', { type: 'button', onclick: fn }, text);
const when = t => t ? new Date(t * 1000).toLocaleString([], { dateStyle: 'medium', timeStyle: 'short' }) : 'Never';
const dur = s => { const p = n => String(n).padStart(2, '0'); s = Math.floor(s); return (s >= 3600 ? Math.floor(s / 3600) + ':' : '') + p(Math.floor(s / 60) % 60) + ':' + p(s % 60); };
const hm = m => String(Math.floor(m / 60)).padStart(2, '0') + ':' + String(m % 60).padStart(2, '0');
const mins = v => { const [a, b] = v.split(':').map(Number); return a * 60 + b; };
const DAYS = ['Sun', 'Mon', 'Tue', 'Wed', 'Thu', 'Fri', 'Sat'];
const MOODS = ['happy', 'curious', 'sleepy', 'mischievous', 'playful', 'grumpy'];
const FACES = [...MOODS, 'excited', 'shy', 'thinking', 'connecting', 'alert', 'celebration'];
const facts = rows => h('dl', {}, rows.flatMap(([k, v]) => [h('dt', {}, k), h('dd', {}, v)]));

// ---- form fields: [key, label, type, options] ----
function field([key, label, type, opt = {}], value) {
  if (type === 'check') return h('label', { className: 'check' }, h('input', { type: 'checkbox', name: key, checked: !!value }), label);
  if (type === 'days') return h('fieldset', { className: 'days wide', name: key }, h('legend', {}, label), DAYS.map((d, i) =>
    h('label', { className: 'check' }, h('input', { type: 'checkbox', value: 1 << i, checked: !!(value >> i & 1) }), d)));
  if (type === 'select') return h('label', {}, label, h('select', { name: key }, opt.values.map(v => {
    const [val, text] = Array.isArray(v) ? v : [v, v];
    return h('option', { value: val, selected: val === value }, text);
  })));
  const p = { name: key, type: type === 'minute' ? 'time' : type, required: !opt.optional };
  for (const k of ['min', 'max', 'maxLength', 'placeholder', 'autocomplete']) if (k in opt) p[k] = opt[k];
  p.value = type === 'minute' ? hm(value) : value ?? '';
  return h('label', {}, label, h('input', p), opt.hint && h('span', { className: 'hint' }, opt.hint));
}
function collect(form, fields) {
  const out = {};
  for (const [key, , type, opt = {}] of fields) {
    const e = form.elements[key];
    if (type === 'check') out[key] = e.checked;
    else if (type === 'days') out[key] = [...form.querySelectorAll('fieldset[name=' + key + '] input:checked')].reduce((a, x) => a | +x.value, 0);
    else if (type === 'number') out[key] = +e.value;
    else if (type === 'minute') out[key] = mins(e.value);
    else if (!(opt.optional && e.value === '')) out[key] = e.value;
  }
  return out;
}
function settings(fields, data, save, text = 'Save') {
  return h('form', { className: 'grid', onsubmit: async e => { e.preventDefault(); await save(collect(e.target, fields)); } },
    fields.map(f => field(f, data[f[0]])), h('button', {}, text));
}
const section = (path, fields, data) => settings(fields, data, v => act('PUT', path, v, 'Saved'));

// ---- views ----
const views = {
  async Overview(v) {
    const s = await api('GET', '/status');
    v.append(h('h2', {}, 'Now'), facts([
      ['Mood', s.expression], ['Sleep', s.sleep], ['Focus', s.focus ? 'On' : 'Off'],
      ['Battery', s.battery.percent === undefined ? 'Not measured' : 'About ' + s.battery.percent + '%, ' + s.battery.state],
      ['Wi-Fi', s.wifi.online ? s.wifi.ssid + ', ' + s.wifi.rssi + ' dBm' : 'Offline'],
      ['Last NVD sync', s.cve.syncing ? 'In progress' : when(s.cve.lastSync) + (s.cve.error ? ' (' + s.cve.error + ')' : '')],
      ['Unread CVEs', String(s.cve.unacknowledged)],
      ['Next reminder', s.nextReminder ? s.nextReminder.title + ', ' + when(s.nextReminder.at) : 'None'],
      ['Notifications', s.notifications.join(', ') || 'None']
    ]), h('div', { className: 'row' },
      button('Celebrate', () => act('POST', '/celebrate', null, 'Hooray!')),
      button('Clear notifications', async () => { await act('POST', '/notifications/clear', null, 'Cleared'); render(); }),
      s.sleep === 'awake' ? button('Sleep now', async () => { await act('POST', '/sleep/now'); render(); })
        : button('Wake up', async () => { await act('POST', '/sleep/wake'); render(); })));
  },
  async Personality(v) {
    const d = await api('GET', '/personality'), F = [
      ['randomized', 'Change mood at random', 'check'], ['timeBased', 'Adjust for time of day', 'check'],
      ['idleSeconds', 'Average seconds between changes', 'number', { min: 5, max: 3600 }]];
    const W = MOODS.map(m => [m, m[0].toUpperCase() + m.slice(1) + ' weight', 'number', { min: 0, max: 100 }]);
    v.append(h('h2', {}, 'Expression now'), settings([['expression', 'Expression', 'select', { values: FACES }]], d,
      x => act('PUT', '/personality', x, 'Expression set'), 'Show'),
      h('h2', {}, 'Mood mix'), settings([...F, ...W], { ...d, ...d.weights }, x => {
        const weights = Object.fromEntries(MOODS.map(m => [m, x[m]]));
        return act('PUT', '/personality', { randomized: x.randomized, timeBased: x.timeBased, idleSeconds: x.idleSeconds, weights }, 'Saved');
      }), h('p', { className: 'hint' }, 'Weights are relative, so they do not need to add up to 100.'));
    await dates(v);
  },
  async Touch(v) {
    v.append(h('h2', {}, 'Gesture timing'), section('/touch', [
      ['tapGapMs', 'Longest gap between taps (ms)', 'number', { min: 150, max: 800 }],
      ['longMs', 'Long press (ms)', 'number', { min: 800, max: 4000 }],
      ['veryLongMs', 'Sleep press (ms)', 'number', { min: 2000, max: 10000 }],
      ['comboMs', 'Combination window (ms)', 'number', { min: 300, max: 2000 }],
      ['debounceMs', 'Debounce (ms)', 'number', { min: 5, max: 100 }],
      ['secrets', 'Secret combinations', 'check']], await api('GET', '/touch')));
  },
  async Clock(v) {
    const d = await api('GET', '/clock');
    const Z = [['IST-5:30', 'India'], ['UTC0', 'UTC'], ['GMT0BST,M3.5.0/1,M10.5.0', 'United Kingdom'], ['CET-1CEST,M3.5.0,M10.5.0/3', 'Central Europe'],
      ['EST5EDT,M3.2.0,M11.1.0', 'US Eastern'], ['CST6CDT,M3.2.0,M11.1.0', 'US Central'], ['PST8PDT,M3.2.0,M11.1.0', 'US Pacific'],
      ['<+04>-4', 'Gulf'], ['<+08>-8', 'Singapore'], ['JST-9', 'Japan'], ['AEST-10AEDT,M10.1.0,M4.1.0/3', 'Sydney']];
    const tz = h('input', { id: 'tz', value: d.tz, required: true, maxLength: 47 });
    const pick = h('select', { onchange: e => { if (e.target.value) tz.value = e.target.value; } }, h('option', { value: '' }, 'Custom'),
      Z.map(([a, b]) => h('option', { value: a, selected: a === d.tz }, b)));
    v.append(h('h2', {}, 'Clock'), facts([['Device time', d.synced ? when(d.now) : 'Not set yet'], ['Last NTP sync', when(d.lastSync)]]), h('p'),
      h('form', { className: 'grid', onsubmit: e => { e.preventDefault(); const f = e.target.elements; act('PUT', '/clock', { tz: tz.value, ntp: f.ntp.value, use24h: f.use24h.checked }, 'Saved'); } },
        h('label', {}, 'Region', pick), h('label', {}, 'Timezone rule (POSIX)', tz),
        field(['ntp', 'NTP server', 'text', { maxLength: 47 }], d.ntp), field(['use24h', '24-hour format', 'check'], d.use24h), h('button', {}, 'Save')));
    v.append(h('h2', {}, 'Display'), section('/display', [['brightness', 'Brightness (1 to 255)', 'number', { min: 1, max: 255 }],
      ['quietAfterMin', 'Dim after minutes without touch (0 = never)', 'number', { min: 0, max: 1440 }]], await api('GET', '/display')));
  },
  async Productivity(v) {
    const d = await api('GET', '/productivity'), go = (verb, body) => async () => { await act('POST', '/productivity/' + verb, body); render(); };
    const names = { idle: 'Not running', focus: 'Focus', shortBreak: 'Short break', longBreak: 'Long break' }, t0 = Date.now();
    const pomo = h('span'), sw = h('span'), cd = h('span');
    const tick = () => {
      const e = (Date.now() - t0) / 1000;
      pomo.textContent = names[d.phase] + (d.waiting ? ', finished' : d.phase === 'idle' ? '' : ', ' + dur(Math.max(0, d.phaseLeft - e)) + ' left');
      sw.textContent = dur(d.stopwatchMs / 1000 + (d.stopwatchRunning ? e : 0));
      cd.textContent = d.countdownLeft ? dur(Math.max(0, d.countdownLeft - e)) : 'Not running';
    };
    tick(); timer = setInterval(tick, 1000);
    const len = h('input', { type: 'number', min: 1, max: 1440, value: 10, required: true });
    v.append(h('h2', {}, 'Pomodoro'), pomo, h('div', { className: 'row' }, button(d.waiting ? 'Start next phase' : 'Start', go('start', { type: 'pomodoro' })), button('Stop', go('stop', { type: 'pomodoro' }))),
      h('h2', {}, 'Stopwatch'), sw, h('div', { className: 'row' }, button(d.stopwatchRunning ? 'Pause' : 'Start', go(d.stopwatchRunning ? 'stop' : 'start', { type: 'stopwatch' })), button('Reset', go('stop', { type: 'stopwatchReset' }))),
      h('h2', {}, 'Countdown'), cd, h('form', { className: 'grid', onsubmit: e => { e.preventDefault(); go('start', { type: 'countdown', seconds: len.value * 60 })(); } }, h('label', {}, 'Minutes', len), h('button', {}, 'Start')),
      h('div', { className: 'row' }, button('Stop countdown', go('stop', { type: 'countdown' })), button(d.focusMode ? 'Turn focus mode off' : 'Turn focus mode on', go(d.focusMode ? 'stop' : 'start', { type: 'focus' }))),
      h('h2', {}, 'Settings'), section('/productivity/config', [
        ['focusMin', 'Focus (minutes)', 'number', { min: 1, max: 240 }], ['shortMin', 'Short break (minutes)', 'number', { min: 1, max: 120 }],
        ['longMin', 'Long break (minutes)', 'number', { min: 1, max: 240 }], ['cyclesBeforeLong', 'Focus phases before a long break', 'number', { min: 1, max: 12 }],
        ['autoAdvance', 'Start the next phase automatically', 'check'], ['focusQuiet', 'Quiet ordinary notifications during focus', 'check'],
        ['summaryMinute', 'Daily summary minute of day (1080 = 18:00, -1 = off)', 'number', { min: -1, max: 1439 }]], d.config),
      h('h2', {}, 'Recent days'), d.days.length ? facts(d.days.slice(-7).reverse().map(x => [new Date(x.day * 864e5).toLocaleDateString([], { timeZone: 'UTC', dateStyle: 'medium' }),
        x.focusMin + ' min focus, ' + x.pomodoros + ' pomodoros, ' + x.reminders + ' reminders, ' + x.hydration + ' drinks'])) : h('p', { className: 'hint' }, 'Completed focus phases will appear here.'));
  },
  async Reminders(v) {
    const d = await api('GET', '/reminders');
    const F = [['title', 'Title', 'text', { maxLength: 32 }], ['description', 'Details', 'text', { maxLength: 96, optional: true }],
      ['at', 'Date and time', 'datetime-local'], ['recurrence', 'Repeat', 'select', { values: [['once', 'Once'], ['daily', 'Daily'], ['weekly', 'Weekly'], ['custom', 'Custom interval']] }],
      ['weekdays', 'Days (weekly)', 'days'], ['everyMin', 'Minutes between (custom)', 'number', { min: 0, max: 43200 }],
      ['leadMin', 'Notify minutes early', 'number', { min: 0, max: 120 }], ['meeting', 'This is a meeting', 'check'], ['enabled', 'Enabled', 'check']];
    const box = h('div'), local = t => { const x = new Date(t * 1000); return new Date(x - x.getTimezoneOffset() * 6e4).toISOString().slice(0, 16); };
    const edit = r => {
      const base = r ? { ...r, at: local(r.scheduledAt) } : { at: local(Date.now() / 1000 + 3600), recurrence: 'once', weekdays: 0, everyMin: 60, leadMin: 0, enabled: true };
      box.replaceChildren(h('h2', {}, r ? 'Edit reminder' : 'New reminder'), settings(F, base, async x => {
        const at = Math.floor(new Date(x.at) / 1000), timed = !r || x.at !== base.at || ['recurrence', 'weekdays', 'everyMin'].some(k => x[k] !== base[k]);
        const b = { title: x.title, description: x.description || '', leadMin: x.leadMin, meeting: x.meeting, enabled: x.enabled };
        if (timed) Object.assign(b, { scheduledAt: at, recurrence: x.recurrence, weekdays: x.weekdays, everyMin: x.everyMin });
        if (await act(r ? 'PUT' : 'POST', '/reminders' + (r ? '/' + r.id : ''), b, 'Reminder saved')) render();
      }, r ? 'Save changes' : 'Add reminder'));
      if (r) box.scrollIntoView();
    };
    const doit = (r, action) => async () => { await act('POST', '/reminders/' + r.id + '/action', { action, snoozeMin: 10 }); render(); };
    v.append(h('h2', {}, 'Reminders'));
    if (!d.items.length) v.append(h('p', { className: 'hint' }, 'No reminders yet. Add the first one below.'));
    for (const r of d.items) {
      const open = ['scheduled', 'due', 'snoozed'].includes(r.status);
      v.append(h('div', { className: 'item' }, h('strong', {}, r.title), h('p', {}, when(r.status === 'snoozed' ? r.snoozeUntil : r.scheduledAt) + ', ' + r.recurrence + ', ' + (r.enabled ? r.status : 'off')), r.description && h('p', {}, r.description),
        h('div', { className: 'row' }, open && button('Complete', doit(r, 'complete')), r.status === 'due' && button('Snooze 10 min', doit(r, 'snooze')), r.status === 'due' && button('Dismiss', doit(r, 'dismiss')),
          button('Edit', () => edit(r)), button('Delete', async () => { await act('DELETE', '/reminders/' + r.id, null, 'Reminder deleted'); render(); }))));
    }
    v.append(box); edit(null);
    if (d.history.length) v.append(h('h2', {}, 'History'), facts(d.history.slice(-10).reverse().map(x => [when(x.at), x.title + ': ' + x.action])));
  },
  async Hydration(v) {
    const d = await api('GET', '/hydration');
    v.append(h('h2', {}, 'Hydration'), h('p', {}, !d.enabled ? 'Off' : d.due ? 'Due now' : 'Next in ' + dur(d.secondsLeft)),
      h('div', { className: 'row' }, button('I drank water', async () => { await act('POST', '/hydration/drink', null, 'Logged'); render(); }), button('Snooze', async () => { await act('POST', '/hydration/snooze', null, 'Snoozed'); render(); })),
      section('/hydration', [['enabled', 'Remind me to drink', 'check'], ['intervalMin', 'Interval in minutes (30, 45, 60, 90 or your own)', 'number', { min: 5, max: 720 }],
        ['snoozeMin', 'Snooze (minutes)', 'number', { min: 1, max: 120 }]], d), h('p', { className: 'hint' }, 'Counts what you confirm, not what you actually drink. Paused during sleep.'));
  },
  async Sleep(v) {
    const d = await api('GET', '/sleep');
    v.append(h('h2', {}, 'Sleep'), h('p', {}, 'State: ' + d.state), section('/sleep', [
      ['scheduled', 'Follow a schedule', 'check'], ['bedMinute', 'Bedtime', 'minute'], ['wakeMinute', 'Wake-up time', 'minute'], ['days', 'Nights', 'days'],
      ['inactivityMin', 'Sleep after minutes without touch (0 = off)', 'number', { min: 0, max: 1440 }],
      ['allowCriticalCve', 'Show critical CVEs during sleep', 'check'], ['allowReminders', 'Show reminders during sleep', 'check'],
      ['wifiInSleep', 'Keep Wi-Fi on during sleep', 'check'], ['deepSleep', 'Use deep sleep', 'check']], d),
      h('p', { className: 'hint' }, 'Deep sleep saves the most power, but this dashboard and CVE checks stop until Pikachu wakes. Inactivity sleep is an estimate, not sleep detection.'));
  },
  async Battery(v) {
    const d = await api('GET', '/battery');
    v.append(h('h2', {}, 'Battery'), d.supported ? facts([['Estimated level', d.percent === undefined ? 'No valid reading' : 'About ' + d.percent + '%'], ['Voltage', d.millivolts ? (d.millivolts / 1000).toFixed(2) + ' V' : 'None'],
      ['State', d.state], ['Measured', when(d.measuredAt)], ['Charging', 'Not measurable on this board']])
      : h('p', {}, 'Battery level is off because this board has no built-in voltage sensing. Hardware.md explains how to add it.'),
      h('h2', {}, 'Warnings'), section('/battery', [['lowPct', 'Low below (%)', 'number', { min: 5, max: 50 }], ['criticalPct', 'Critical below (%)', 'number', { min: 1, max: 30 }]], d));
  },
  async CVEs(v) {
    const [d, c] = await Promise.all([api('GET', '/cve'), api('GET', '/cve/config')]);
    v.append(h('h2', {}, 'Alerts'), h('p', {}, d.syncing ? 'Checking NVD now' : 'Last check: ' + when(d.lastSync) + (d.error ? '. Last error: ' + d.error : '')),
      d.truncated && h('p', { className: 'high' }, 'The last period had more records than Pikachu can read, so some may be missing.'),
      h('div', { className: 'row' }, button('Check now', async () => { if (await act('POST', '/cve/sync', null, 'Check requested')) setTimeout(render, 2500); }), d.unacknowledged > 0 && button('Mark all read', async () => { await act('POST', '/cve/ack', { all: true }); render(); })));
    if (!d.items.length) v.append(h('p', { className: 'hint' }, 'No matching Critical or High CVEs so far.'));
    for (const r of d.items) v.append(h('div', { className: 'item' }, h('strong', {}, h('a', { href: 'https://nvd.nist.gov/vuln/detail/' + encodeURIComponent(r.id), target: '_blank', rel: 'noreferrer' }, r.id)), ' ',
      h('span', { className: r.severity }, r.severity + (r.score10 ? ' ' + (r.score10 / 10).toFixed(1) : '')), h('p', {}, r.summary),
      h('p', {}, r.product + (r.match === 'cpe' ? ' (product match)' : ' (keyword match, may not affect you)') + ', published ' + when(r.published)),
      !r.acknowledged && button('Mark read', async () => { await act('POST', '/cve/ack', { id: r.id }); render(); })));
    const list = h('div', { className: 'wide' });
    const row = (w = { name: '', cpe: '', keyword: '', enabled: true }) => {
      const e = h('div', { className: 'watch' }, h('input', { type: 'checkbox', checked: w.enabled, 'aria-label': 'Enabled' }),
        ...[['name', 'Name', 23], ['cpe', 'CPE vendor:product', 71], ['keyword', 'Keywords', 47]].map(([k, l, n]) => h('input', { value: w[k], placeholder: l, 'aria-label': l, 'data-k': k, maxLength: n, required: k === 'name' })),
        button('Remove', () => e.remove()));
      return e;
    };
    list.append(...c.watchlist.map(row));
    v.append(h('h2', {}, 'Monitoring'), h('form', { className: 'grid', onsubmit: async e => {
      e.preventDefault();
      const f = e.target.elements, b = { enabled: f.enabled.checked, intervalHours: +f.intervalHours.value,
        watchlist: [...list.children].map(x => ({ enabled: x.querySelector('[type=checkbox]').checked, ...Object.fromEntries([...x.querySelectorAll('[data-k]')].map(i => [i.dataset.k, i.value.trim()])) })) };
      if (f.apiKey.value) b.apiKey = f.apiKey.value.trim();
      if (await act('PUT', '/cve/config', b, 'Saved')) render();
    } }, field(['enabled', 'Check NVD for new CVEs', 'check'], c.enabled), field(['intervalHours', 'Hours between checks', 'number', { min: 2, max: 168 }], c.intervalHours),
      field(['apiKey', 'NVD API key (optional)', 'password', { optional: true, maxLength: 39, autocomplete: 'off', hint: c.apiKeySet ? 'A key is saved. Leave blank to keep it.' : 'Makes checks faster.' }], ''),
      h('div', { className: 'wide' }, h('h2', {}, 'Watchlist'), h('p', { className: 'hint' }, 'Up to 24 entries. Separate alternatives with |')), list,
      h('div', { className: 'row wide' }, button('Add technology', () => list.children.length < 24 ? list.append(row()) : toast('The watchlist is full'))), h('button', {}, 'Save')));
  },
  async System(v) {
    const d = await api('GET', '/system'), kb = n => Math.round(n / 1024) + ' KB';
    v.append(h('h2', {}, 'System'), facts([['Firmware', d.firmware], ['Uptime', dur(d.uptime)], ['Free memory', kb(d.heapFree) + ' (lowest ' + kb(d.heapMin) + ')'], ['Storage', kb(d.fsUsed) + ' of ' + kb(d.fsTotal)],
      ['Wi-Fi signal', d.rssi + ' dBm'], ['Processor', d.cpuMhz + ' MHz'], ['Dropped events', String(d.eventsDropped)]]),
      h('div', { className: 'row' }, button('Download settings', async () => {
        try {
          const url = URL.createObjectURL(new Blob([JSON.stringify(await api('GET', '/system/backup'), null, 2)], { type: 'application/json' }));
          h('a', { href: url, download: 'pikachu-settings.json' }).click(); setTimeout(() => URL.revokeObjectURL(url), 1000);
        } catch (e) { toast(e.message); }
      }), button('Restart', () => act('POST', '/system/restart', null, 'Restarting'))),
      h('label', {}, 'Restore settings from a file', h('input', { type: 'file', accept: '.json', onchange: async e => {
        try { await api('PUT', '/system/backup', JSON.parse(await e.target.files[0].text())); toast('Settings restored'); } catch (x) { toast(x.message); }
      } })), h('p', { className: 'hint' }, 'Settings files leave out passwords and the NVD key.'),
      h('h2', {}, 'Change dashboard password'), settings([['current', 'Current password', 'password', { autocomplete: 'current-password' }], ['next', 'New password (8 characters or more)', 'password', { autocomplete: 'new-password', maxLength: 64 }]], {},
        async x => { if (await act('PUT', '/system/password', x, 'Password changed')) showLogin(); }, 'Change password'));
  }
};
async function dates(v) {
  const d = await api('GET', '/dates'), text = h('textarea', { rows: 4, placeholder: '25/12 Holiday' }, d.items.map(x => x.day + '/' + x.month + ' ' + x.label).join('\n'));
  v.append(h('h2', {}, 'Special dates'), h('form', { className: 'grid', onsubmit: e => {
    e.preventDefault();
    const items = [];
    for (const l of text.value.split('\n').map(s => s.trim()).filter(Boolean)) {
      const m = l.match(/^(\d+)\/(\d+)\s*(.*)$/);
      if (!m) return toast('Use day/month, then a label: ' + l);
      items.push({ day: +m[1], month: +m[2], label: m[3].slice(0, 19) });
    }
    act('PUT', '/dates', { items }, 'Saved');
  } }, h('label', { className: 'wide' }, 'One per line: day/month and a short label (up to 8)', text), h('button', {}, 'Save')));
}

// ---- shell ----
async function render() {
  const name = Object.keys(views).find(n => n.toLowerCase() === location.hash.slice(1)) || 'Overview';
  clearInterval(timer);
  const v = h('div'), stamp = render.stamp = {};
  for (const a of $('nav').children) a.textContent === name ? a.setAttribute('aria-current', 'page') : a.removeAttribute('aria-current');
  try { await views[name](v); } catch (e) { v.replaceChildren(h('p', {}, e.message), button('Try again', render)); }
  if (render.stamp !== stamp) return;       // a newer view was opened meanwhile
  $('view').replaceChildren(v);
  if (current !== name && current) $('view').focus();
  current = name;
}
async function pulse() {
  if ($('app').hidden || document.hidden) return;
  try {
    const s = await api('GET', '/status');
    $('clock').textContent = s.localTime;
    $('moodText').textContent = s.sleep === 'awake' ? s.expression : 'asleep';
    $('face').className = s.sleep !== 'awake' || s.expression === 'sleepy' ? 'closed' : '';
  } catch (e) { $('moodText').textContent = 'unreachable'; }
}
function showLogin() { csrf = ''; clearInterval(timer); $('app').hidden = true; $('login').hidden = false; $('password').focus(); }
function showApp() { $('login').hidden = true; $('app').hidden = false; pulse(); render(); }
$('nav').append(...Object.keys(views).map(n => h('a', { href: '#' + n.toLowerCase() }, n)));
$('loginForm').addEventListener('submit', async e => {
  e.preventDefault();
  $('loginError').textContent = '';
  try { csrf = (await api('POST', '/login', { password: $('password').value })).csrf; $('password').value = ''; showApp(); }
  catch (x) { $('loginError').textContent = x.message; }
});
$('logout').addEventListener('click', async () => { await act('POST', '/logout'); showLogin(); });
addEventListener('hashchange', render);
setInterval(pulse, 15000);
api('GET', '/session').then(r => { csrf = r.csrf; showApp(); }).catch(showLogin);
