export function dollars(cents: number): string {
  const sign = cents < 0 ? '−' : '';
  const value = (Math.abs(cents) / 100).toLocaleString('en-US', {
    minimumFractionDigits: 2,
    maximumFractionDigits: 2,
  });
  return `${sign}$${value}`;
}

export function signed(cents: number): string {
  return (cents > 0 ? '+' : '') + dollars(cents);
}

/** Short enough for a chart label: $85, $12.5k, $1M. */
export function short(cents: number): string {
  const value = cents / 100;
  const format = (n: number, unit: string) => `$${Number(n.toFixed(n < 100 ? 1 : 0))}${unit}`;
  if (value >= 1_000_000) return format(value / 1_000_000, 'M');
  if (value >= 1_000) return format(value / 1_000, 'k');
  return `$${Math.round(value)}`;
}
