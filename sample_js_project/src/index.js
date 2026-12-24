'use strict';
// Entry point of the JavaScript sample project.
const { formatPrice } = require('./utils');
const { ApiClient } = require('./services/api');
const settings = require('./config/settings.json');
const { riskyParse, describe } = require('./helpers/math');
const path = require('path');
const fs = require('fs');

const template = fs.readFileSync(path.join(__dirname, '..', 'data', 'template.html'), 'utf8');

async function main() {
  const client = new ApiClient(settings.baseUrl);
  const items = await client.list();
  items.forEach((item) => console.log(formatPrice(item.price), describe(item)));
  console.log(riskyParse('{"a":1}'), template.length);
}

main();
