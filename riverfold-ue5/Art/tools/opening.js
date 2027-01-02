/* Makes the pictures of the loading screen from Art/pictures/opening/source: node Art/tools/opening.js (needs playwright). Then opening.py for the picture while the program starts. */
const {chromium} = require('playwright'), fs = require('fs'), path = require('path');
const out = path.join(__dirname, '../pictures/opening/');
(async () => {
	const browser = await chromium.launch();
	async function make(name, wide, high, scale, layers, html = '') {
		const page = await browser.newPage({viewport: {width: wide, height: high}, deviceScaleFactor: scale});
		await page.setContent('<body style="margin:0;overflow:hidden">' + html + layers.map(l => `<img style="position:absolute;left:0;top:0" src="data:image/svg+xml;base64,${fs.readFileSync(out + 'source/' + l + '.svg').toString('base64')}">`).join(''), {waitUntil: 'load'});
		await page.screenshot({path: out + 'opening-' + name + '.png', omitBackground: true});
		await page.close();
	}
	for (const [i, time] of [[0, 'day'], [1, 'night']]) {
		await make(time, 2580, 1080, 4 / 3, ['back' + i, 'bridge' + i]);
		await make('station-' + time, 340, 240, 8 / 3, ['station' + i]);
	}
	await make('train', 484, 96, 8 / 3, ['train']);
	await make('ship', 390, 180, 2, ['ship']);
	await make('smoke', 128, 128, 1, [], '<div style="width:128px;height:128px;background:radial-gradient(closest-side,#fff 62%,#fff0 100%)"></div>');
	await browser.close();
})();
