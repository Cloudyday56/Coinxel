// The panel for buying and selling options, and the list of the ones you hold.
import type { Engine, OptionHolding, State } from './engine';
import { dollars, signed } from './format';

const $ = <T extends HTMLElement = HTMLButtonElement>(id: string) => document.getElementById(id) as T;

/** "2 × $100 call" */
export function optionName(o: { quantity: number; strike: number; call: boolean }): string {
  const strike = dollars(o.strike).replace(/\.00$/, '');
  return `${o.quantity} × ${strike} ${o.call ? 'call' : 'put'}`;
}

const WHY: Record<string, string> = {
  cash: 'You do not have the cash for that premium',
  margin: 'Not enough cash behind you to sell that many',
  late: 'Too close to the last day to start an option',
};

export function optionsUi(engine: Engine, dates: string[]) {
  let call = true;
  let written = false;
  let ownStrike = false; // until you type one, the strike follows today's price
  let state: State;

  const strikeInput = $<HTMLInputElement>('strike');
  const daysSelect = $<HTMLSelectElement>('days');
  const countInput = $<HTMLInputElement>('optionCount');

  const terms = () => ({
    strike: Math.round((Number(strikeInput.value) || 0) * 100),
    days: Number(daysSelect.value),
    count: Math.min(99, Math.max(1, Math.floor(Number(countInput.value)) || 1)),
  });

  function renderForm() {
    if (!ownStrike) strikeInput.value = String(Math.max(1, Math.round(state.price / 100)));
    for (const [id, on] of [['isCall', call], ['isPut', !call], ['isBuy', !written], ['isSell', written]] as const) {
      $(id).setAttribute('aria-pressed', String(on));
    }
    const { strike, days, count } = terms();
    const quote = engine.quote(call, written, strike, days, count);
    $('optionGo').textContent = `${written ? 'Sell' : 'Buy'} ${count} ${call ? 'call' : 'put'}${count > 1 ? 's' : ''}`;
    $('optionGo').disabled = !quote || quote.refusal !== '';
    $('optionQuote').textContent = !quote ? 'Type a strike price of at least $1'
      : quote.refusal === 'late' ? ''
      : `Premium ${dollars(quote.premium)} each · you ${written ? 'get' : 'pay'} ${dollars(quote.premium * count)}` +
        ` · expires ${dates[quote.expiry].slice(5)}`;
    $('optionWhy').textContent = quote ? WHY[quote.refusal] ?? '' : '';
    $('optionMeaning').textContent = written
      ? `You ${call ? 'sell at the strike' : 'buy at the strike'} if it pays for them: you owe the difference.`
      : `Pays you when the price is ${call ? 'above' : 'below'} the strike.`;
  }

  function item(o: OptionHolding) {
    const li = document.createElement('li');
    const gain = o.written ? o.paid - o.value : o.value - o.paid;
    const left = o.expiry - state.day;
    const info = document.createElement('div');
    info.innerHTML = `<b>${o.written ? 'sold ' : ''}${optionName(o)}</b><br>` +
      `${left === 0 ? 'last day today' : `${left} day${left > 1 ? 's' : ''} left`} · worth ${dollars(o.value)} ` +
      `<span class="${gain > 0 ? 'gain' : gain < 0 ? 'loss' : ''}">${signed(gain)}</span>`;
    const buttons = document.createElement('div');
    buttons.className = 'row';
    const add = (text: string, color: string, enabled: boolean, act: () => void) => {
      const button = document.createElement('button');
      button.textContent = text;
      button.className = color;
      button.disabled = !enabled;
      button.onclick = act;
      buttons.append(button);
    };
    if (o.written) {
      add(`Buy back ${dollars(o.value)}`, 'buy', state.traders[0].cash >= o.value, () => engine.closeOption(o.id));
    } else {
      add(o.payout > 0 ? `Exercise ${dollars(o.payout)}` : 'Exercise', 'deposit', o.payout > 0,
        () => engine.exercise(o.id));
      add(`Sell ${dollars(o.value)}`, 'teal', true, () => engine.closeOption(o.id));
    }
    li.append(info, buttons);
    return li;
  }

  $('isCall').onclick = () => { call = true; renderForm(); };
  $('isPut').onclick = () => { call = false; renderForm(); };
  $('isBuy').onclick = () => { written = false; renderForm(); };
  $('isSell').onclick = () => { written = true; renderForm(); };
  strikeInput.oninput = () => { ownStrike = true; renderForm(); };
  $('strikeNow').onclick = () => { ownStrike = false; renderForm(); };
  daysSelect.onchange = () => { renderForm(); daysSelect.blur(); };
  countInput.oninput = renderForm;
  $('optionGo').onclick = () => {
    const { strike, days, count } = terms();
    engine.openOption(call, written, strike, days, count);
  };

  return (next: State, visible: boolean) => {
    state = next;
    renderForm();
    $('holdings').hidden = !visible || state.options.length === 0;
    $('holdingList').replaceChildren(...state.options.map(item));
  };
}
