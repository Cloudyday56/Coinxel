import './style.css';
import { Chart } from './chart';
import { loadEngine, type Account, type MarginCall, type State, type TradeEvent } from './engine';
import { dollars, signed } from './format';
import { openLink, shareLink } from './share';

const $ = <T extends HTMLElement = HTMLButtonElement>(id: string) => document.getElementById(id) as T;

// Registered before the C++ loads, so these keys reach the page first and the
// 3D window's own keyboard handling doesn't swallow typing in the number box.
let onKey: (e: KeyboardEvent) => void = () => {};
window.addEventListener('keydown', (e) => {
  e.stopImmediatePropagation();
  onKey(e);
}, true);

async function start() {
  const engine = await loadEngine($<HTMLCanvasElement>('canvas'));
  await document.fonts.load("16px 'Sniglet'");
  $('loading').remove();

  const dates = engine.dates();
  const quantityInput = $<HTMLInputElement>('quantity');
  const radiusInput = $<HTMLInputElement>('radius');
  const hideFuture = $<HTMLInputElement>('hideFuture');
  const chart = new Chart($<HTMLCanvasElement>('chart'), engine, () => Number(radiusInput.value));

  // ---- scenery: the page behind the chart takes the scene's colour ----
  const themeButtons = [...document.querySelectorAll<HTMLButtonElement>('#views button[data-theme]')];
  const themeColors = ['#fff6e2', '#442a60'];
  function setTheme(next: number) {
    const theme = themeColors[next] ? next : 0;
    engine.setTheme(theme);
    document.body.style.background = themeColors[theme];
    document.body.classList.toggle('dark', theme === 1); // dark panels
    chart.redraw();
    themeButtons.forEach((b, i) => b.setAttribute('aria-pressed', String(i === theme)));
    localStorage.setItem('coinxel-scene', String(theme));
  }
  themeButtons.forEach((b, i) => (b.onclick = () => setTheme(i)));
  setTheme(Number(localStorage.getItem('coinxel-scene')));

  // ---- chart tools and size ----
  const setTool = (tool: 'bend' | 'draw') => {
    chart.tool = tool;
    for (const id of ['bend', 'draw']) $(id).setAttribute('aria-pressed', String(id === tool));
  };
  $('bend').onclick = () => setTool('bend');
  $('draw').onclick = () => setTool('draw');
  setTool('bend');

  let dock = 250;
  const setDock = (height: number) => {
    dock = Math.min(window.innerHeight * 0.8, Math.max(190, height));
    document.documentElement.style.setProperty('--dock', `${dock}px`);
    // A tall chart moves in between the side panels, so you can still trade.
    $<HTMLElement>('timeline').classList.toggle('big', dock > 320);
    $('expand').textContent = dock > 320 ? 'Small chart' : 'Big chart';
  };
  $('expand').onclick = () => setDock(dock > 320 ? 250 : window.innerHeight * 0.7);
  const grip = $<HTMLElement>('grip');
  grip.onpointerdown = (e) => grip.setPointerCapture(e.pointerId);
  grip.onpointermove = (e) => {
    if (grip.hasPointerCapture(e.pointerId)) setDock(window.innerHeight - 14 - e.clientY);
  };
  let state: State = engine.state();
  // 0 overview, 1 you, 2 Sam. In Sam's view the buttons act as Sam.
  let view = 0;
  const asSam = () => view === 2;

  const quantity = () => Math.min(99, Math.max(1, Math.floor(Number(quantityInput.value)) || 1));

  function renderTradeButtons() {
    const n = quantity();
    const total = state.price * n;
    const me = state.traders[asSam() ? 1 : 0];
    const them = state.traders[asSam() ? 0 : 1];
    const sam = asSam();
    // Only you can go short, and only by your own choice: in Sam's view the
    // buttons never borrow shares on your behalf.
    const covering = !sam && me.shares < 0;
    const shorting = !sam && me.shares <= 0;
    const borrowed = sam ? 0 : n - Math.max(0, me.shares);
    // The same rule as the C++: equity of at least half of what you would owe.
    const equity = me.cash + me.shares * state.price;
    const backed = !sam && (borrowed <= 0 || 2 * equity >= (n - me.shares) * state.price);
    const canSell = sam ? me.shares >= n : backed;

    const small = (text: string) => `<small>${text}</small>`;
    const amount = `${n} · ${dollars(total)}`;
    $('buy').innerHTML = covering ? `Buy to cover${small(amount)}`
      : `${sam ? 'Sam buys' : 'Buy'} ${n}${small(dollars(total))}`;
    $('sell').innerHTML = shorting ? `Sell short${small(amount)}`
      : `${sam ? 'Sam sells' : 'Sell'} ${n}${small(borrowed > 0 ? `${borrowed} borrowed` : dollars(total))}`;
    $('buy').disabled = me.cash < total || them.shares < n;
    $('sell').disabled = !canSell || them.cash < total;

    $('deposit').textContent = asSam() ? 'Sam +$1,000' : 'Add $1,000';
    $('depositBig').textContent = asSam() ? 'Sam +$10,000' : 'Add $10,000';
    // Say why a button is off, and announce a margin call on the day it happens.
    const why: string[] = [];
    const call = state.calls.find((c) => c.day === state.day);
    if (call) why.push(`Margin call! ${call.shares} bought back at ${dollars(call.price)}`);
    if (me.cash >= total && them.shares < n) {
      why.push(sam ? (them.shares > 0 ? `You only have ${them.shares} to sell` : 'You have none to sell')
        : `Sam only has ${them.shares} to sell`);
    }
    if (!sam && !backed) {
      const most = Math.max(0, Math.floor((2 * equity) / state.price) + me.shares);
      why.push(most > 0 ? `Your cash only backs selling ${most}` : 'Not enough cash to sell short');
    }
    if (canSell && them.cash < total) why.push(`${sam ? 'You only have' : 'Sam only has'} ${dollars(them.cash)}`);
    $('why').textContent = why.join(' · ');
  }

  function renderAccount() {
    // The overview compares both traders; a trader's view shows only theirs.
    const columns = view === 0 ? [0, 1] : [view - 1];
    const row = (label: string, value: (a: Account) => string, tone?: (a: Account) => number, extra = '') =>
      `<tr class="${extra}"><td>${label}</td>` +
      columns.map((i) => {
        const t = tone ? tone(state.traders[i]) : 0;
        return `<td class="${t > 0 ? 'gain' : t < 0 ? 'loss' : ''}">${value(state.traders[i])}</td>`;
      }).join('') + '</tr>';
    $('account').innerHTML = '<table><tr><th></th>' +
      columns.map((i) => `<th>${['You', 'Sam'][i]}</th>`).join('') + '</tr>' +
      row('Cash', (a) => dollars(a.cash)) +
      row('Shares', (a) => (a.shares < 0 ? `owes ${-a.shares}` : String(a.shares))) +
      row('Average price', (a) => (a.shares !== 0 ? dollars(a.averageCost) : '–')) +
      (columns.some((i) => state.traders[i].shares < 0)
        ? row('Cost to buy back', (a) => (a.shares < 0 ? dollars(-a.shares * state.price) : '–')) +
          row('Margin call at', (a) => (a.shares < 0 ? dollars(a.marginLine) : '–'), (a) => (a.shares < 0 ? -1 : 0))
        : '') +
      row('Unrealized P/L', (a) => signed(a.unrealized), (a) => a.unrealized, 'gap') +
      row('Realized P/L', (a) => signed(a.realized), (a) => a.realized) +
      row('Total P/L', (a) => signed(a.totalProfit), (a) => a.totalProfit) +
      row('Money put in', (a) => dollars(a.deposited), undefined, 'gap') +
      '</table>';
  }

  const goToDay = (day: number, text: string) => {
    const go = document.createElement('button');
    go.className = 'go';
    go.textContent = `${dates[day].slice(5)} · ${text}`;
    go.onclick = () => engine.setDay(day);
    return go;
  };

  function tradeItem(event: TradeEvent) {
    const item = document.createElement('li');
    if (!event.applied) {
      item.className = 'skipped';
      const buyerIsSam = event.type === 'sell';
      item.title = event.refusal === 'margin'
        ? 'Not enough cash to back a short sale that large'
        : event.refusal === 'cash'
        ? `${buyerIsSam ? 'Sam' : 'You'} did not have the cash that day`
        : `${buyerIsSam ? 'You' : 'Sam'} did not have the shares that day`;
    }
    // Told from the viewed trader's side.
    const bought = (event.type === 'buy') !== asSam();
    let verb = bought ? 'bought' : 'sold';
    if (!asSam() && event.applied) {
      if (event.type === 'sell' && event.sharesAfter < 0) verb = 'shorted';
      if (event.type === 'buy' && event.sharesAfter - event.quantity < 0) verb = 'covered';
    }
    const what = event.type === 'deposit'
      ? `${event.toSam ? 'Sam got' : 'Added'} $${(event.quantity * 1000).toLocaleString('en-US')}`
      : `${asSam() ? 'Sam ' : ''}${verb} ${event.quantity} @ ${dollars(event.price)}`;

    const remove = document.createElement('button');
    remove.className = 'remove';
    remove.textContent = '×';
    remove.setAttribute('aria-label', 'Remove this trade');
    remove.onclick = () => engine.removeEvent(event.id);

    item.append(goToDay(event.day, what), remove);
    return item;
  }

  // A margin call is not something you placed, so it has no remove button.
  function callItem(call: MarginCall) {
    const item = document.createElement('li');
    item.className = 'call';
    item.append(goToDay(call.day, `margin call: ${call.shares} bought back @ ${dollars(call.price)}`));
    return item;
  }

  function renderTrades() {
    // A future margin call would give away the hidden prices.
    const calls = state.calls.filter((c) => !hideFuture.checked || c.day <= state.day);
    $('trades').hidden = state.events.length === 0 && calls.length === 0;
    // In date order; a call happens before that day's trades.
    const items = [
      ...calls.map((c) => ({ order: c.day * 2, node: callItem(c) })),
      ...state.events.map((e) => ({ order: e.day * 2 + 1, node: tradeItem(e) })),
    ].sort((a, b) => a.order - b.order);
    $('tradeList').replaceChildren(...items.map((i) => i.node));
  }

  function render() {
    state = engine.state();
    renderTradeButtons();
    renderAccount();
    renderTrades();
    renderWorld();
    $('undo').disabled = state.events.length === 0;
    $('play').textContent = state.playing ? 'Pause' : 'Play';
    $('back').disabled = state.day === 0;
    $('forward').disabled = state.day === dates.length - 1;
    $('date').textContent = dates[state.day];
    $('dayNumber').textContent = `day ${state.day + 1} of ${dates.length}`;
    chart.update(state, hideFuture.checked, asSam());
  }

  const setQuantity = (n: number) => {
    quantityInput.value = String(Math.min(99, Math.max(1, n)));
    renderTradeButtons();
  };
  $('less').onclick = () => setQuantity(quantity() - 1);
  $('more').onclick = () => setQuantity(quantity() + 1);
  quantityInput.oninput = renderTradeButtons;
  quantityInput.onchange = () => setQuantity(quantity());

  // Events are stored from your side, so Sam buying is you selling.
  $('buy').onclick = () => (asSam() ? engine.sell(quantity()) : engine.buy(quantity()));
  $('sell').onclick = () => (asSam() ? engine.buy(quantity()) : engine.sell(quantity()));
  // Hold a money button down to keep the coins raining.
  const holdToRepeat = (id: string, thousands: number) => {
    const button = $(id);
    let timer = 0;
    const add = () => engine.deposit(asSam(), thousands);
    const stop = () => window.clearTimeout(timer);
    const again = (wait: number) => {
      timer = window.setTimeout(() => {
        add();
        again(110);
      }, wait);
    };
    button.onpointerdown = (e) => {
      if (e.button !== 0) return;
      button.setPointerCapture(e.pointerId);
      add();
      again(350);
    };
    button.onpointerup = button.onpointercancel = button.onlostpointercapture = stop;
    button.onclick = (e) => {
      if (e.detail === 0) add(); // pressed with the keyboard
    };
  };
  holdToRepeat('deposit', 1);
  holdToRepeat('depositBig', 10);

  const viewButtons = [...document.querySelectorAll<HTMLButtonElement>('#views button[data-view]')];
  function setView(next: number) {
    view = next;
    engine.setView(view);
    viewButtons.forEach((b, i) => b.setAttribute('aria-pressed', String(i === view)));
    render();
  }
  viewButtons.forEach((b, i) => (b.onclick = () => setView(i)));
  $('undo').onclick = () => engine.undo();
  $('reset').onclick = () => engine.reset();
  $('newCurve').onclick = () => engine.newCurve();

  // ---- the World panel: curve shape, starting money, sharing ----
  const shapeNames = ['Random', 'Rising', 'Falling', 'Dip', 'Peak', 'Waves', 'Flat'];
  const shapeButtons = shapeNames.map((name, i) => {
    const button = document.createElement('button');
    button.textContent = name;
    button.onclick = () => engine.setShape(i);
    return button;
  });
  $('shapes').replaceChildren(...shapeButtons);

  const showWorld = (open: boolean) => {
    $('world').hidden = !open;
    $('openWorld').setAttribute('aria-expanded', String(open));
  };
  $('openWorld').onclick = () => showWorld(Boolean($('world').hidden));

  const applySettings = () => {
    const read = (id: string) => Math.max(0, Number($<HTMLInputElement>(id).value) || 0);
    engine.setSettings(Math.round(read('yourCash') * 100), Math.round(read('samCash') * 100),
      Math.floor(read('samShares')));
  };
  for (const id of ['yourCash', 'samCash', 'samShares']) $<HTMLInputElement>(id).onchange = applySettings;

  $('share').onclick = async () => {
    const link = shareLink(engine.state());
    history.replaceState(null, '', link);
    try {
      await navigator.clipboard.writeText(link);
      $('share').textContent = 'Link copied!';
    } catch {
      window.prompt('Copy this link', link); // the clipboard is not always allowed
    }
    setTimeout(() => ($('share').textContent = 'Copy link to this world'), 2000);
  };

  const speed = $<HTMLSelectElement>('speed');
  speed.onchange = () => {
    engine.setSpeed(Number(speed.value));
    speed.blur();
  };

  function renderWorld() {
    shapeButtons.forEach((b, i) => b.setAttribute('aria-pressed', String(i === state.shape)));
    $<HTMLInputElement>('yourCash').value = String(state.yourCash / 100);
    $<HTMLInputElement>('samCash').value = String(state.samCash / 100);
    $<HTMLInputElement>('samShares').value = String(state.samShares);
  }

  // Open a shared world now, and if another link is pasted into this tab.
  const open = () => {
    if (!openLink(engine)) alert('That world link is damaged, so it was not loaded.');
  };
  window.addEventListener('hashchange', open);
  open();
  $('back').onclick = () => engine.step(-1);
  $('forward').onclick = () => engine.step(1);
  $('play').onclick = () => engine.togglePlay();
  hideFuture.onchange = render;

  const nudge = (cents: number) => {
    engine.beginDrag();
    engine.dragPrice(state.day, state.price + cents, Number(radiusInput.value));
    engine.endDrag();
    state = engine.state(); // so a held key builds on the new price
  };
  onKey = (e) => {
    if (e.target instanceof HTMLInputElement && e.target.type === 'number') return;
    if (e.target instanceof HTMLSelectElement) return;
    if (e.key === 'Escape') showWorld(false);
    const actions: Record<string, () => void> = {
      ' ': () => engine.togglePlay(),
      '1': () => setView(0),
      '2': () => setView(1),
      '3': () => setView(2),
      ArrowLeft: () => engine.step(-1),
      ArrowRight: () => engine.step(1),
      ArrowUp: () => nudge(200),
      ArrowDown: () => nudge(-200),
    };
    const action = actions[e.key];
    if (!action) return;
    e.preventDefault();
    action();
  };

  setView(0);

  // The C++ counts its changes; redraw the page only when that number moves.
  let seen = -1;
  function watch() {
    const version = engine.version();
    if (version !== seen) {
      seen = version;
      render();
    }
    requestAnimationFrame(watch);
  }
  watch();
}

start().catch((error) => {
  $('loading').textContent = 'Coinxel could not start. See the browser console.';
  console.error(error);
});
