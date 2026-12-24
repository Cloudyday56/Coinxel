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
