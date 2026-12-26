// The panel for opening futures, and the list of the ones you hold.
import type { Engine, FutureHolding, State } from './engine';
import { dollars, signed } from './format';

const $ = <T extends HTMLElement = HTMLButtonElement>(id: string) => document.getElementById(id) as T;

/** "10 futures" */
export function futureName(quantity: number): string {
  return `${quantity} future${quantity > 1 ? 's' : ''}`;
}

const WHY: Record<string, string> = {
  margin: 'Not enough cash to set aside for that many',
  late: 'It is the last day',
};

export function futuresUi(engine: Engine, dates: string[]) {
  let sold = false;
  let state: State;

  const daysSelect = $<HTMLSelectElement>('futureDays');
  const countInput = $<HTMLInputElement>('futureCount');

  const terms = () => ({
    days: Number(daysSelect.value),
    count: Math.min(99, Math.max(1, Math.floor(Number(countInput.value)) || 1)),
  });

  function renderForm() {
    $('isLong').setAttribute('aria-pressed', String(!sold));
    $('isShort').setAttribute('aria-pressed', String(sold));
    const { days, count } = terms();
    const quote = engine.quoteFuture(sold, days, count);
    $('futureGo').textContent = `${sold ? 'Sell' : 'Buy'} ${futureName(count)}`;
    $('futureGo').disabled = !quote || quote.refusal !== '';
    $('futureQuote').textContent = !quote || quote.refusal === 'late' ? ''
      : `Controls ${dollars(quote.controls)} · sets aside ${dollars(quote.deposit)}` +
        ` · ends ${dates[quote.expiry].slice(5)}`;
    $('futureWhy').textContent = quote ? WHY[quote.refusal] ?? '' : '';
    $('futureMeaning').textContent =
      `Each day the price ${sold ? 'falls' : 'rises'}, you are paid the change. ` +
      `Each day it ${sold ? 'rises' : 'falls'}, you pay it.`;
  }

  function item(f: FutureHolding) {
    const li = document.createElement('li');
    const left = f.expiry - state.day;
    const info = document.createElement('div');
    info.innerHTML = `<b>${f.sold ? 'sold' : 'bought'} ${futureName(f.quantity)} at ${dollars(f.entry)}</b><br>` +
      `${left} day${left > 1 ? 's' : ''} left · so far ` +
      `<span class="${f.earned > 0 ? 'gain' : f.earned < 0 ? 'loss' : ''}">${signed(f.earned)}</span>`;
    const buttons = document.createElement('div');
    buttons.className = 'row';
    const close = document.createElement('button');
    close.textContent = 'Close';
    close.className = 'teal';
    close.onclick = () => engine.closeFuture(f.id);
    buttons.append(close);
    li.append(info, buttons);
    return li;
  }

  $('isLong').onclick = () => { sold = false; renderForm(); };
  $('isShort').onclick = () => { sold = true; renderForm(); };
  daysSelect.onchange = () => { renderForm(); daysSelect.blur(); };
  countInput.oninput = renderForm;
  $('futureGo').onclick = () => {
    const { days, count } = terms();
    engine.openFuture(sold, days, count);
  };

  return (next: State, visible: boolean) => {
    state = next;
    renderForm();
    $('futureHoldings').hidden = !visible || state.futures.length === 0;
    $('futureList').replaceChildren(...state.futures.map(item));
  };
}
