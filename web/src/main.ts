import './style.css';
import { Chart } from './chart';
import { loadEngine, type Account, type MarginCall, type State, type TradeEvent } from './engine';
import { dollars, signed } from './format';
import { optionName, optionsUi } from './options';
import { futureName, futuresUi } from './futures';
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
  // Until its first frame the 3D canvas is black, so show it only after that.
  requestAnimationFrame(() => requestAnimationFrame(() => document.body.classList.add('ready')));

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
  const renderOptions = optionsUi(engine, dates);
  const renderFutures = futuresUi(engine, dates);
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
    // buttons never borrow shares on your behalf. C++ applies the rules.
    const covering = !sam && me.shares < 0;
    const shorting = !sam && me.shares <= 0;
    const borrowed = sam ? 0 : n - Math.max(0, me.shares);
    // Sam selling is you buying, which money set aside for futures can block.
    const held = sam && engine.checkTrade(false, n) === 'reserved';
    const buyRefusal = sam ? '' : engine.checkTrade(false, n);
    const sellRefusal = sam ? '' : engine.checkTrade(true, n);

    const small = (text: string) => `<small>${text}</small>`;
    const amount = `${n} · ${dollars(total)}`;
    $('buy').innerHTML = covering ? `Buy to cover${small(amount)}`
      : `${sam ? 'Sam buys' : 'Buy'} ${n}${small(dollars(total))}`;
    $('sell').innerHTML = shorting ? `Sell short${small(amount)}`
      : `${sam ? 'Sam sells' : 'Sell'} ${n}${small(borrowed > 0 ? `${borrowed} borrowed` : dollars(total))}`;
    $('buy').disabled = sam ? me.cash < total || them.shares < n : buyRefusal !== '';
    $('sell').disabled = sam ? me.shares < n || them.cash < total || held : sellRefusal !== '';

    // Say why a button is off, and announce a margin call on the day it happens.
    const why: string[] = [];
    const call = state.calls.find((c) => c.day === state.day);
    if (call) why.push(`Margin call! ${calledText(call)}`);
    if (sam) {
      if (me.cash >= total && them.shares < n) {
        why.push(them.shares > 0 ? `You only have ${them.shares} to sell` : 'You have none to sell');
      }
      if (me.shares >= n && them.cash < total) why.push(`You only have ${dollars(them.cash)}`);
      else if (held) why.push(`${dollars(them.setAside)} of your cash is set aside for futures`);
    } else {
      if (buyRefusal === 'shares') why.push(`Sam only has ${them.shares} to sell`);
      if (buyRefusal === 'reserved') why.push(`${dollars(me.setAside)} of your cash is set aside for futures`);
      if (sellRefusal === 'cash') why.push(`Sam only has ${dollars(them.cash)}`);
      if (sellRefusal === 'margin') {
        let most = n - 1;
        while (most > 0 && engine.checkTrade(true, most) === 'margin') most--;
        why.push(most > 0 ? `Your cash only backs selling ${most}` : 'Not enough cash to sell short');
      }
    }
    $('why').textContent = why.join(' · ');
  }

  function calledText(call: MarginCall) {
    const parts = [];
    if (call.shares > 0) parts.push(`${call.shares} share${call.shares > 1 ? 's' : ''}`);
    if (call.options > 0) parts.push(`${call.options} option${call.options > 1 ? 's' : ''}`);
    const done = parts.length > 0 ? [`${parts.join(' and ')} bought back for ${dollars(call.cost)}`] : [];
    if (call.futures > 0) done.push(`${call.futures} future${call.futures > 1 ? 's' : ''} closed`);
    return done.join(', ');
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
      (columns.includes(0) && state.traders[0].setAside > 0
        ? row('Set aside', (a) => (a === state.traders[0] ? dollars(a.setAside) : '–'))
        : '') +
      (columns.includes(0) && state.traders[0].futuresToday !== 0
        ? row('Futures today', (a) => (a === state.traders[0] ? signed(a.futuresToday) : '–'),
          (a) => a.futuresToday)
        : '') +
      row('Shares', (a) => (a.shares < 0 ? `owes ${-a.shares}` : String(a.shares))) +
      row('Average price', (a) => (a.shares !== 0 ? dollars(a.averageCost) : '–')) +
      (state.options.length > 0 && columns.includes(0)
        ? row('Options value', (a) => (a === state.traders[0] ? signed(a.optionValue) : '–'))
        : '') +
      (columns.some((i) => state.traders[i].shares < 0)
        ? row('Cost to buy back', (a) => (a.shares < 0 ? dollars(-a.shares * state.price) : '–'))
        : '') +
      (columns.some((i) => state.traders[i].marginAbove > 0 || state.traders[i].marginBelow > 0)
        ? row('Margin call at',
          (a) => [a.marginAbove > 0 ? dollars(a.marginAbove) : '',
            a.marginBelow > 0 ? `under ${dollars(a.marginBelow)}` : ''].filter(Boolean).join('<br>') || '–',
          (a) => (a.marginAbove > 0 || a.marginBelow > 0 ? -1 : 0))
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

  const REFUSED: Record<string, string> = {
    margin: 'Not enough cash behind you for that',
    late: 'Too close to the last day',
    gone: 'That option is no longer open that day',
    worthless: 'There was nothing to gain that day',
    reserved: 'That cash was set aside for futures',
  };

  function describe(event: TradeEvent) {
    if (event.type === 'deposit') {
      return `${event.toSam ? 'Sam got' : 'Added'} $${(event.quantity * 1000).toLocaleString('en-US')}`;
    }
    if (event.type === 'buy' || event.type === 'sell') {
      // Told from the viewed trader's side.
      const bought = (event.type === 'buy') !== asSam();
      let verb = bought ? 'bought' : 'sold';
      if (!asSam() && event.applied) {
        if (event.type === 'sell' && event.sharesAfter < 0) verb = 'shorted';
        if (event.type === 'buy' && event.sharesAfter - event.quantity < 0) verb = 'covered';
      }
      return `${asSam() ? 'Sam ' : ''}${verb} ${event.quantity} @ ${dollars(event.price)}`;
    }
    if (event.type === 'future') {
      return `${event.sold ? 'sold' : 'bought'} ${futureName(event.quantity)} @ ${dollars(event.price)}`;
    }
    if (event.type === 'closeFuture') {
      const total = event.applied ? `, ${signed(event.amount)} in all` : '';
      return `closed ${event.sold ? 'sold' : 'bought'} ${futureName(event.quantity)}${total}`;
    }
    const name = optionName({ quantity: event.quantity, strike: event.strike!, call: event.call! });
    const money = event.applied ? ` ${signed(event.amount)}` : '';
    if (event.type === 'option') return `${event.written ? 'sold' : 'bought'} ${name}${money}`;
    if (event.type === 'exercise') return `exercised ${name}${money}`;
    return `${event.written ? 'bought back' : 'sold back'} ${name}${money}`;
  }

  function tradeItem(event: TradeEvent) {
    const item = document.createElement('li');
    if (!event.applied) {
      item.className = 'skipped';
      const buyerIsSam = event.type === 'sell';
      item.title = event.refusal === 'cash'
        ? `${buyerIsSam ? 'Sam' : 'You'} did not have the cash that day`
        : event.refusal === 'shares' ? `${buyerIsSam ? 'You' : 'Sam'} did not have the shares that day`
        : REFUSED[event.refusal];
    }
    const remove = document.createElement('button');
    remove.className = 'remove';
    remove.textContent = '×';
    remove.setAttribute('aria-label', 'Remove this trade');
    remove.onclick = () => engine.removeEvent(event.id);

    item.append(goToDay(event.day, describe(event)), remove);
    return item;
  }

  // What happens by itself has no remove button.
  function newsItem(day: number, text: string, tone: string) {
    const item = document.createElement('li');
    item.className = tone;
    item.append(goToDay(day, text));
    return item;
  }

  function renderTrades() {
    // Something still to come would give away the hidden prices.
    const known = <T extends { day: number }>(list: T[]) =>
      list.filter((c) => !hideFuture.checked || c.day <= state.day);
    const calls = known(state.calls);
    const ends = known(state.settlements);
    const futureEnds = known(state.futureEnds);
    $('trades').hidden = state.events.length + calls.length + ends.length + futureEnds.length === 0;
    // In date order; these happen before that day's trades. What is still ahead
    // is worded that way and faded.
    const items = [
      ...ends.map((s) => {
        const ahead = s.day > state.day;
        const what = s.amount === 0 ? (ahead ? 'will expire worthless' : 'expired worthless')
          : s.written ? `${ahead ? 'will be' : 'was'} exercised ${signed(s.amount)}`
          : `${ahead ? 'will pay' : 'paid out'} ${signed(s.amount)}`;
        const text = `${s.written ? 'sold ' : ''}${optionName(s)} ${what}`;
        return { order: s.day * 3, node: newsItem(s.day, text, ahead ? 'ahead' : '') };
      }),
      ...futureEnds.map((f) => {
        const ahead = f.day > state.day;
        const text = `${f.sold ? 'sold' : 'bought'} ${futureName(f.quantity)} ` +
          `${ahead ? 'will end' : 'ended'} ${signed(f.earned)}`;
        return { order: f.day * 3, node: newsItem(f.day, text, ahead ? 'ahead' : '') };
      }),
      ...calls.map((c) => ({
        order: c.day * 3 + 1,
        node: newsItem(c.day, `${c.day > state.day ? 'margin call ahead' : 'margin call'}: ${calledText(c)}`,
          c.day > state.day ? 'call ahead' : 'call'),
      })),
      ...state.events.map((e) => ({ order: e.day * 3 + 2, node: tradeItem(e) })),
    ].sort((a, b) => a.order - b.order);
    $('tradeList').replaceChildren(...items.map((i) => i.node));
  }

  function render() {
    state = engine.state();
    renderTradeButtons();
    renderAccount();
    renderTrades();
    renderWorld();
    renderOptions(state, !asSam());
    renderFutures(state, !asSam());
    $<HTMLButtonElement>('openOptions').disabled = asSam();
    $<HTMLButtonElement>('openFutures').disabled = asSam();
    if (asSam()) {
      showOptions(false);
      showFutures(false);
    }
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

  const showPanel = (panel: string, button: string, open: boolean) => {
    $(panel).hidden = !open;
    $(button).setAttribute('aria-expanded', String(open));
  };
  // The panels share one spot, so opening one closes the others.
  const panels = { world: 'openWorld', options: 'openOptions', futures: 'openFutures' };
  function show(panel: keyof typeof panels, open: boolean) {
    for (const [name, button] of Object.entries(panels)) {
      if (name === panel) showPanel(name, button, open);
      else if (open) showPanel(name, button, false);
    }
  }
  const showWorld = (open: boolean) => show('world', open);
  function showOptions(open: boolean) {
    show('options', open);
  }
  function showFutures(open: boolean) {
    show('futures', open);
  }
  $('openWorld').onclick = () => showWorld(Boolean($('world').hidden));
  $('openOptions').onclick = () => showOptions(Boolean($('options').hidden));
  $('openFutures').onclick = () => showFutures(Boolean($('futures').hidden));

  // The stalls in the 3D world work like their buttons. A drag turns the world
  // instead, so only a press that stays put counts as a click.
  const stage = $<HTMLCanvasElement>('canvas');
  const stallButton = (e: PointerEvent) => {
    const stall = engine.stallAt(e.offsetX, e.offsetY);
    return stall ? $<HTMLButtonElement>(stall === 'options' ? 'openOptions' : 'openFutures') : null;
  };
  let pressed: { x: number; y: number } | null = null;
  stage.addEventListener('pointerdown', (e) => {
    pressed = e.button === 0 ? { x: e.clientX, y: e.clientY } : null;
  });
  stage.addEventListener('pointerup', (e) => {
    if (pressed && Math.hypot(e.clientX - pressed.x, e.clientY - pressed.y) < 5) stallButton(e)?.click();
    pressed = null;
  });
  stage.addEventListener('pointermove', (e) => {
    const button = e.buttons === 0 ? stallButton(e) : null;
    stage.style.cursor = button && !button.disabled ? 'pointer' : '';
  });

  const applySettings = () => {
    const read = (id: string) => Math.max(0, Number($<HTMLInputElement>(id).value) || 0);
    engine.setSettings(Math.round(read('yourCash') * 100), Math.round(read('samCash') * 100),
      Math.floor(read('samShares')), Math.floor(read('jumpiness')));
  };
  for (const id of ['yourCash', 'samCash', 'samShares', 'jumpiness']) $<HTMLInputElement>(id).onchange = applySettings;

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
    $<HTMLInputElement>('jumpiness').value = String(state.jumpiness);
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
    if (e.key === 'Escape') {
      showWorld(false);
      showOptions(false);
      showFutures(false);
    }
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
