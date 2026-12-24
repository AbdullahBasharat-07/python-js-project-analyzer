/** Formats a number as a price. */
function formatPrice(value) {
  return '$' + value.toFixed(2);
}

/** Never used by anyone: dead code. */
function unusedHelper(text) {
  var trimmed = text.trim();
  if (trimmed == '') return null;
  return trimmed;
}

function internalOnly() {
  return 42;
}

module.exports = { formatPrice, unusedHelper, internalOnly };
