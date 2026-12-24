import './style.css';
import { Chart } from './chart';
import { loadEngine, type State } from './engine';
import { dollars, signed } from './format';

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
  let state: State = engine.state();

  const quantity = () => Math.min(99, Math.max(1, Math.floor(Number(quantityInput.value)) || 1));

  function renderTradeButtons() {
    const n = quantity();
    const total = dollars(state.price * n);
    $('buy').innerHTML = `Buy ${n}<small>${total}</small>`;
    $('sell').innerHTML = `Sell ${n}<small>${total}</small>`;
    $('buy').disabled = state.cash < state.price * n;
    $('sell').disabled = state.shares < n;
  }

  function renderAccount() {
    const row = (label: string, value: string, tone = 0, extra = '') =>
      `<div class="${extra}"><span>${label}</span><span class="${tone > 0 ? 'gain' : tone < 0 ? 'loss' : ''}">${value}</span></div>`;
    $('account').innerHTML = [
      row('Cash', dollars(state.cash)),
      row('Shares', String(state.shares)),
      row('Average cost', state.shares > 0 ? dollars(state.averageCost) : '–'),
      row('Unrealized P/L', signed(state.unrealized), state.unrealized, 'gap'),
      row('Realized P/L', signed(state.realized), state.realized),
      row('Total P/L', signed(state.totalProfit), state.totalProfit),
      row('Money put in', dollars(state.deposited), 0, 'gap'),
    ].join('');
  }

  function renderTrades() {
    $('trades').hidden = state.events.length === 0;
    $('tradeList').replaceChildren(...state.events.map((event) => {
      const item = document.createElement('li');
      if (!event.applied) {
        item.className = 'skipped';
        item.title = event.type === 'buy' ? 'Not enough cash on that day' : 'Not enough shares on that day';
      }
      const what = event.type === 'deposit'
        ? 'Added $1,000'
        : `${event.type === 'buy' ? 'Bought' : 'Sold'} ${event.quantity} @ ${dollars(event.price)}`;

      const go = document.createElement('button');
      go.className = 'go';
      go.textContent = `${dates[event.day].slice(5)} · ${what}`;
      go.onclick = () => engine.setDay(event.day);

      const remove = document.createElement('button');
      remove.className = 'remove';
      remove.textContent = '×';
      remove.setAttribute('aria-label', 'Remove this trade');
      remove.onclick = () => engine.removeEvent(event.id);

      item.append(go, remove);
      return item;
    }));
  }

  function render() {
    state = engine.state();
    renderTradeButtons();
    renderAccount();
    renderTrades();
    $('undo').disabled = state.events.length === 0;
    $('play').textContent = state.playing ? 'Pause' : 'Play';
    $('back').disabled = state.day === 0;
    $('forward').disabled = state.day === dates.length - 1;
    $('date').textContent = dates[state.day];
    $('dayNumber').textContent = `day ${state.day + 1} of ${dates.length}`;
    chart.update(state, hideFuture.checked);
  }

  const setQuantity = (n: number) => {
    quantityInput.value = String(Math.min(99, Math.max(1, n)));
    renderTradeButtons();
  };
  $('less').onclick = () => setQuantity(quantity() - 1);
  $('more').onclick = () => setQuantity(quantity() + 1);
  quantityInput.oninput = renderTradeButtons;
  quantityInput.onchange = () => setQuantity(quantity());

  $('buy').onclick = () => engine.buy(quantity());
  $('sell').onclick = () => engine.sell(quantity());
  $('deposit').onclick = () => engine.deposit();
  $('undo').onclick = () => engine.undo();
  $('reset').onclick = () => engine.reset();
  $('newCurve').onclick = () => engine.newCurve();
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
    const actions: Record<string, () => void> = {
      ' ': () => engine.togglePlay(),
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
