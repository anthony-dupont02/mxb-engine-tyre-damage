const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const html = fs.readFileSync(path.join(__dirname, '..', 'SetupPilot MX - Analyseur.html'), 'utf8');
new vm.Script(html.split('<script>')[1].split('</script>')[0]);
const historique = html.split('/* ---------- historique ---------- */')[1].split('/* ----------')[0];
const elements = new Map();
let chargerCsv;
const contexte = vm.createContext({
    $: id => {
        if (!elements.has(id)) elements.set(id, { value: '', innerHTML: '' });
        return elements.get(id);
    },
    setupDrop: (_zone, _fichier, charger) => { chargerCsv = charger; },
    document: { querySelectorAll: () => [] },
    num: valeur => valeur == null || valeur === '' ? NaN : parseFloat(String(valeur).replace(',', '.')),
    t: cle => cle === 'cols' ? {} : cle
});
vm.runInContext(historique, contexte);
const entete = 'date;moto;piste;reglage;test;tours;meilleur_tour;meilleur_tour_ms;score;roulage_s;sauts;prochain_reglage;conseil';
const normal = '2026-12-08;Suzuki;Piste;Normal;1;2;1:40;100000;80;180;4;;Conseil historique';
const bride = '2026-12-08;Suzuki;Piste;Bride;2;2;0:50;50000;99;180;4;;[MXED:BRIDAGE] Conseil conserve';
chargerCsv('historique.csv', [entete, normal, bride].join('\n'));
assert.equal(vm.runInContext('H[0].combo', contexte), 86);
assert.equal(vm.runInContext('H[1].combo', contexte), -1);
const rendu = elements.get('tbl').innerHTML;
assert.match(rendu, /class="best"[^>]*>.*?<td>Normal<\/td>/);
assert.match(rendu, /limitedBadge/);
assert.match(rendu, /Conseil conserve/);
assert.doesNotMatch(rendu, /\[MXED:BRIDAGE\]/);
chargerCsv('ancien.csv', [entete, normal].join('\n'));
assert.equal(vm.runInContext('H[0].invalid', contexte), false);
chargerCsv('filtre.csv', [entete, bride].join('\n'));
assert.doesNotMatch(elements.get('tbl').innerHTML, /class="best"/);
const autrePiste = '07/12/2026 10:30;"Suzuki; ""Essai""";"Piste; courte";Rapide;3;2;0:40;40000;70;100;2;;"Conseil; conserve"';
const autreMoto = '08/12/2026 09:00;Honda;Piste;Test Honda;4;1;1:10;70000;75;100;1;;Ancien format';
chargerCsv('groupes.csv', [entete, normal, bride, autrePiste, autreMoto].join('\r\n'));
assert.equal(vm.runInContext('H[0].combo', contexte), 86);
assert.equal(vm.runInContext('H[2].moto', contexte), 'Suzuki; "Essai"');
assert.equal(vm.runInContext('H[2].piste', contexte), 'Piste; courte');
assert.equal(vm.runInContext('H[2].conseil', contexte), 'Conseil; conserve');
assert.equal((elements.get('tbl').innerHTML.match(/class="best"/g) || []).length, 3);

elements.get('fEligibles').checked = true;
elements.get('fEligibles').onchange();
assert.doesNotMatch(elements.get('tbl').innerHTML, /<td>Bride<\/td>/);
elements.get('fEligibles').checked = false;
elements.get('fTrack').value = 'Piste';
elements.get('fTrack').onchange();
assert.equal((elements.get('tbl').innerHTML.match(/class="best"/g) || []).length, 2);
assert.doesNotMatch(elements.get('tbl').innerHTML, /<td>Rapide<\/td>/);
assert.equal(vm.runInContext("dateHistorique('31/01/2026 18:30')", contexte), '2026-01-31T18:30');

chargerCsv('vide.csv', '');
assert.equal(vm.runInContext('H.length', contexte), 0);
const tours = html.split('/* ---------- tours alignés sur la position de piste ---------- */')[1].split('/* ----------')[0];
vm.runInContext(tours, contexte);
const echantillons = (intervalle) => ({
    t: Array.from({length: 901}, (_, i) => i * intervalle),
    positionPiste: Array.from({length: 901}, (_, i) => ((i + 15) % 300) / 300),
    crash: Array(901).fill(false), ev: { botF: [350], botR: [], spin: [450] }
});
const a = echantillons(0.10), b = echantillons(0.11);
contexte.a = a;
contexte.b = b;
assert.equal(vm.runInContext('toursComplets(a).length', contexte), 2);
assert.ok(Math.abs(vm.runInContext('tempsSurTour(toursComplets(a)[0], .5)', contexte) - 15) < .001);
assert.ok(Math.abs(vm.runInContext('tempsSurTour(toursComplets(b)[0], 1) - tempsSurTour(toursComplets(a)[0], 1)', contexte) - 3) < .001);
assert.equal(vm.runInContext('incidentsSurPortion(a, toursComplets(a)[0], 0, .25).join(" / ")', contexte), '1 / 0');
a.crash[500] = true;
assert.equal(vm.runInContext('toursComplets(a).length', contexte), 1);
a.positionPiste.fill(-1);
assert.equal(vm.runInContext('toursComplets(a).length', contexte), 0);
const e1 = echantillons(0.10), e2 = echantillons(0.11);
e1.meta = {piste: 'Circuit'};
e2.meta = {piste: 'Circuit'};
e1.facteurGaz = Array(901).fill(1);
e1.facteurFrein = Array(901).fill(1);
e2.facteurGaz = Array(901).fill(1);
e2.facteurFrein = Array(901).fill(1);
e1.facteurGaz[350] = 0.6;
e2.facteurFrein[450] = 0.7;
contexte.T = {'A.csv': e1, 'B.csv': e2};
let marques = 0;
const tracage = {
    beginPath() {}, stroke() {},
    fillRect(...valeurs) { assert.ok(valeurs.every(Number.isFinite)); ++marques; },
    moveTo(x, y) { assert.ok(Number.isFinite(x) && Number.isFinite(y)); },
    lineTo(x, y) { assert.ok(Number.isFinite(x) && Number.isFinite(y)); },
    fillText(_texte, x, y) { assert.ok(Number.isFinite(x) && Number.isFinite(y)); }
};
contexte.prep = () => [tracage, 640, 210];
vm.runInContext('actualiserChoixTours()', contexte);
assert.equal(elements.get('lapA').value, '0');
assert.equal(elements.get('lapB').value, '2');
assert.equal(elements.get('lapExport').disabled, false);
elements.get('lapA').value = '0';
elements.get('lapB').value = '2';
marques = 0;
vm.runInContext('dessinerTours()', contexte);
assert.equal(elements.get('lapChart').hidden, false);
assert.match(elements.get('lapTable').innerHTML, /\+0\.75 s/);
assert.match(elements.get('lapTable').innerHTML, /60 % \/ 100 %/);
assert.match(elements.get('lapTable').innerHTML, /100 % \/ 70 %/);
assert.equal(elements.get('lapMechanical').textContent, 'lapBars');
assert.equal(marques, 2);
const csvComparatif = vm.runInContext('comparatifCsv(choixTours[0], choixTours[2])', contexte);
const exportRelu = vm.runInContext('lireCsvHistorique', contexte)(csvComparatif);
assert.equal(exportRelu.length, 4);
assert.equal(exportRelu[0].piste, 'Circuit');
assert.equal(exportRelu[0].fichier_a, 'A.csv');
assert.equal(exportRelu[0].fichier_b, 'B.csv');
assert.equal(exportRelu[0].ecart_b_moins_a_s, '0,750');
assert.equal(exportRelu[0].gaz_min_a_pct, '60');
assert.equal(vm.runInContext('celluleComparatifCsv("=1+1")', contexte), "'=1+1");
assert.equal(vm.runInContext('celluleComparatifCsv(-0.75)', contexte), '-0,750');
let clicExport = 0, urlLiberee = false;
contexte.Blob = Blob;
contexte.URL = {
    createObjectURL(blob) { assert.ok(blob.size > 0); return 'blob:comparatif'; },
    revokeObjectURL(url) { assert.equal(url, 'blob:comparatif'); urlLiberee = true; }
};
contexte.setTimeout = action => action();
contexte.document.body = { appendChild() {} };
contexte.document.createElement = () => ({
    click() {
        assert.equal(this.download, 'SetupPilot-comparaison-tours.csv');
        assert.equal(this.href, 'blob:comparatif');
        ++clicExport;
    },
    remove() {}
});
elements.get('lapExport').onclick();
assert.equal(clicExport, 1);
assert.ok(urlLiberee);
delete e1.facteurGaz;
delete e1.facteurFrein;
delete e2.facteurGaz;
delete e2.facteurFrein;
vm.runInContext('dessinerTours()', contexte);
assert.match(elements.get('lapTable').innerHTML, /— \/ —/);
assert.equal(elements.get('lapMechanical').textContent, 'lapNoLimits');
e2.meta.piste = 'Autre circuit';
vm.runInContext('dessinerTours()', contexte);
assert.equal(elements.get('lapChart').hidden, true);
assert.equal(elements.get('lapStatus').textContent, 'lapTrack');
assert.equal(elements.get('lapExport').disabled, true);
elements.get('lapExport').onclick();
assert.equal(clicExport, 1);
vm.runInContext('actualiserTourB()', contexte);
assert.equal(elements.get('lapB').value, '1');
assert.doesNotMatch(elements.get('lapB').innerHTML, /B\.csv/);
console.log('SetupPilot : CSV, classement, tours complets, écarts et incidents vérifiés.');

// 3.0 RC6 : verdict A / B et type de piste
{
    const verdict = html.split('/* ---------- verdict A / B (3.0 RC6) ---------- */')[1].split('/* ---------- télémétrie')[0];
    const ctx = vm.createContext({ num: v => v == null || v === '' ? NaN : parseFloat(String(v).replace(',', '.')), t: k => k, esc: x => x, $: () => ({}) });
    vm.runInContext(verdict, ctx);
    assert.equal(vm.runInContext('terrainDevine("Lommel")', ctx), 2);
    assert.equal(vm.runInContext('terrainDevine("Muddy Creek")', ctx), 3);
    assert.equal(vm.runInContext('terrainDevine("Desert Ranch")', ctx), 4);
    assert.equal(vm.runInContext('terrainDevine("Anaheim SX")', ctx), 5);
    assert.equal(vm.runInContext('terrainDevine("Bahrain")', ctx), 1);
    ctx.A = { piste: 'P', moto: 'M', sauts: '10', talon_av: '4', talon_ar: '2', roulage_s: '300', osc_av: '5', osc_ar: '5', guidonnage_s: '2', patinage_pct: '15', vitesse_virage: '40', meilleur_tour_ms: '100000', score: '70' };
    ctx.B = { piste: 'P', moto: 'M', sauts: '10', talon_av: '1', talon_ar: '0', roulage_s: '300', osc_av: '5', osc_ar: '5', guidonnage_s: '2', patinage_pct: '15', vitesse_virage: '43', meilleur_tour_ms: '99000', score: '80' };
    const r = JSON.parse(vm.runInContext('JSON.stringify(comparerEssais(A, B))', ctx));
    const g = Object.fromEntries(r.map(x => [x.crit, x.gagnant]));
    assert.equal(g.recep, 'B'); assert.equal(g.stab, null); assert.equal(g.motri, null);
    assert.equal(g.virage, 'B'); assert.equal(g.chrono, 'B'); assert.equal(g.score, 'B');
    ctx.B.piste = 'Q';
    const r2 = JSON.parse(vm.runInContext('JSON.stringify(comparerEssais(A, B))', ctx));
    assert.ok(!r2.some(x => x.crit === 'chrono'));   // pistes différentes : pas de chrono
    console.log('OK: analyzer verdict A/B and track type.');
}
