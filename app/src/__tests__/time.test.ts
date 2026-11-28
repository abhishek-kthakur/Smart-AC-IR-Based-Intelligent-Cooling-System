import { describeDays, formatTime12, formatUptime, newId } from '@/utils/time';

describe('formatTime12', () => {
  it.each([
    [0, 0, '12:00 AM'],
    [7, 5, '07:05 AM'],
    [12, 30, '12:30 PM'],
    [23, 59, '11:59 PM'],
  ])('%i:%i -> %s', (h, m, expected) => {
    expect(formatTime12(h, m)).toBe(expected);
  });
});

describe('describeDays', () => {
  it('names common patterns', () => {
    expect(describeDays([0, 1, 2, 3, 4, 5, 6])).toBe('Every day');
    expect(describeDays([5, 4, 3, 2, 1])).toBe('Weekdays');
    expect(describeDays([6, 0])).toBe('Weekends');
    expect(describeDays([])).toBe('Never');
    expect(describeDays([1, 3, 3])).toBe('Mon, Wed');
  });
});

describe('formatUptime', () => {
  it('formats seconds', () => {
    expect(formatUptime(59)).toBe('0m');
    expect(formatUptime(3 * 3600 + 5 * 60)).toBe('3h 5m');
    expect(formatUptime(2 * 86400 + 3600)).toBe('2d 1h');
  });
});

describe('newId', () => {
  it('is unique and within the firmware limit of 32 chars', () => {
    const ids = new Set(Array.from({ length: 100 }, newId));
    expect(ids.size).toBe(100);
    for (const id of ids) expect(id.length).toBeLessThanOrEqual(32);
  });
});
