function describe(item) {
  return `${item.name} costs ${item.price}`;
}

function riskyParse(text) {
  try {
    return eval('(' + text + ')');
  } catch (e) {
  }
}

function tangled(a, b, c, d, e, f) {
  if (a) {
    for (let i = 0; i < b; i++) {
      if (c) {
        while (d) {
          if (e == f) {
            console.log('deep');
            console.log('deeper');
            console.log('deepest');
          }
        }
      }
    }
  }
  return a;
  console.log('unreachable');
}

function render(el, html) {
  el.innerHTML = html;
}

module.exports = { describe, riskyParse };
