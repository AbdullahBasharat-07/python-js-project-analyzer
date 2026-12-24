const { formatPrice } = require('../src/utils');
test('formats', () => expect(formatPrice(2)).toBe('$2.00'));
