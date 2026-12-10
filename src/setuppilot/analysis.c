/* SetupPilot MX - analyse des suspensions MX Bikes (partie portable) */
#include "analysis.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

int sl_lang = 0;
#include "traductions_lab.h"

/* 3.7 : texte dans la langue choisie ; espagnol/italien/allemand/portugais par la table
   générée (clé = texte français), l'anglais sert de secours si un texte manque. */
const char *sl_tr(const char *fr, const char *en) {
    int bas = 0, haut = SL_NB_TRAD - 1;
    if (sl_lang <= 0) return fr;
    if (sl_lang == 1 || sl_lang > 5 || !fr) return en;
    while (bas <= haut) {
        int m = (bas + haut) / 2, c = strcmp(fr, SL_TRAD[m].fr);
        if (!c) return SL_TRAD[m].t[sl_lang - 2];
        if (c < 0) haut = m - 1; else bas = m + 1;
    }
    return en;
}
static void setd(SLResult *r, int k, float d, int kind, const char *why);
#define NB 221 /* bins de 0.5 % de 0 à 110 % */

typedef struct { double n; double h[NB]; } Hist;

static void h_add(Hist *h, float c, double w) {
    int k = (int)(c * 200.0f + 0.5f);
    if (k < 0) k = 0;
    if (k >= NB) k = NB - 1;
    h->h[k] += w; h->n += w;
}
static float h_pct(const Hist *h, double p) {
    double acc = 0, target = h->n * p;
    int k;
    if (h->n <= 0) return -1.0f;
    for (k = 0; k < NB; k++) { acc += h->h[k]; if (acc >= target) return k / 200.0f; }
    return (NB - 1) / 200.0f;
}

void sl_default_config(SLConfig *c) {
    c->sagTarget[0] = 0.22f;  /* AV : ~22 % de course pilote dessus */
    c->sagTarget[1] = 0.33f;  /* AR : ~33 % (≈ 100-105 mm sur une 450) */
    c->sagTol = 0.04f;
    c->bottomThr = 0.95f;
    c->usageMin = 0.80f;
}

void sl_buffer_init(SLBuffer *b, float tf, float tr) {
    memset(b, 0, sizeof(*b));
    b->travel[0] = tf > 0.01f ? tf : 0.30f;
    b->travel[1] = tr > 0.01f ? tr : 0.30f;
}
void sl_buffer_free(SLBuffer *b) { free(b->s); b->s = NULL; b->n = b->cap = 0; }
void sl_buffer_clear(SLBuffer *b) { b->n = 0; } /* on garde la calibration */

int sl_buffer_push(SLBuffer *b, const SLSample *s) {
    int w;
    if (b->n == b->cap) {
        size_t nc = b->cap ? b->cap * 2 : 65536;
        SLSample *p = (SLSample *)realloc(b->s, nc * sizeof(SLSample));
        if (!p) return 0;
        b->s = p; b->cap = nc;
    }
    b->s[b->n++] = *s;
    for (w = 0; w < 2; w++) {
        if (s->crashed) continue;
        if (!s->contact[w]) {           /* roue en l'air : détente totale */
            if (!b->cal[w] || s->L[w] > b->Lext[w]) b->Lext[w] = s->L[w];
            b->cal[w] = 1;
        } else if (!b->cal[w] && s->L[w] > b->Lext[w]) {
            b->Lext[w] = s->L[w];       /* estimation provisoire */
        }
    }
    return 1;
}

float sl_live_comp(const SLBuffer *b, int w, float L) {
    float c = (b->Lext[w] - L) / b->travel[w];
    if (c < 0) c = 0;
    if (c > 1.1f) c = 1.1f;
    return c;
}

static float comp(const SLResult *r, int w, float L) {
    float c = (r->Lext[w] - L) / r->travel[w];
    if (c < 0) c = 0;
    if (c > 1.1f) c = 1.1f;
    return c;
}

static void add_reco(SLResult *r, int sev, const char *lng, const char *shrt) {
    int i, j;
    if (r->nReco >= SL_MAX_RECO) return;
    /* insertion triée par gravité décroissante */
    i = r->nReco;
    while (i > 0 && r->recoSeverity[i - 1] < sev) i--;
    for (j = r->nReco; j > i; j--) {
        r->recoSeverity[j] = r->recoSeverity[j - 1];
        memcpy(r->reco[j], r->reco[j - 1], SL_RECO_LEN);
        memcpy(r->recoShort[j], r->recoShort[j - 1], SL_RECO_LEN);
    }
    r->recoSeverity[i] = sev;
    snprintf(r->reco[i], SL_RECO_LEN, "%s", lng);
    snprintf(r->recoShort[i], SL_RECO_LEN, "%s", shrt);
    r->nReco++;
}

/* ---- moteur / géométrie : guidonnage, wheeling, patinage, rupteur, virages ---- */
static void analyze_engine(const SLBuffer *b, SLResult *r) {
    const SLSample *s = b->s;
    size_t i, n = b->n;
    float lastAir = -10, wheelieStart = -1, accelTime = 0, spinTime = 0, fullTime = 0, bogTime = 0, limTime = 0;
    float cornerT = 0; double cornerV = 0; float gearT = 0;
    float revT[64]; int revHead = 0, revCount = 0, sdir = 0; float sext = 0;
    int lim = b->limiter > 0 ? b->limiter : (b->maxRPM > 0 ? (int)(b->maxRPM * 0.97f) : 0);
    int k;
    memset(revT, 0, sizeof revT);
    for (i = 1; i < n; i++) {
        float dt = s[i].t - s[i - 1].t;
        int ground = s[i].contact[0] && s[i].contact[1] && !s[i].crashed;
        if (dt <= 0 || dt > 0.1f) continue;
        if (s[i].crashed && !s[i - 1].crashed) r->crashes++;
        if (!s[i].contact[0] && !s[i].contact[1]) lastAir = s[i].t;

        /* guidonnage : >= 8 inversions du guidon (>1,5°) en 1 s au-dessus de 15 m/s */
        if (ground && s[i].speed > 15.0f) {
            r->fastTime += dt;
            if (sdir >= 0) { if (s[i].steer > sext) sext = s[i].steer; else if (sext - s[i].steer > 1.5f) { sdir = -1; sext = s[i].steer; revT[revHead] = s[i].t; revHead = (revHead + 1) & 63; if (revCount < 64) revCount++; } }
            else           { if (s[i].steer < sext) sext = s[i].steer; else if (s[i].steer - sext > 1.5f) { sdir = 1;  sext = s[i].steer; revT[revHead] = s[i].t; revHead = (revHead + 1) & 63; if (revCount < 64) revCount++; } }
            { int c = 0, j; for (j = 0; j < revCount; j++) if (s[i].t - revT[j] <= 1.0f) c++; if (c >= 8) r->shakeTime += dt; }
        }
        /* wheeling involontaire : roue AV en l'air, AR au sol, gaz ouverts, pas juste après un saut */
        if (s[i].contact[1] && !s[i].contact[0] && !s[i].crashed && s[i].thr > 0.6f && s[i].speed > 3 && s[i].t - lastAir > 0.7f) {
            if (wheelieStart < 0) wheelieStart = s[i].t;
        } else {
            if (wheelieStart >= 0 && s[i].t - wheelieStart >= 0.3f) r->wheelies++;
            wheelieStart = -1;
        }
        /* patinage : roue AR > 125 % de la vitesse, gaz ouverts */
        if (ground && s[i].thr > 0.6f && s[i].speed > 4) {
            accelTime += dt;
            if (s[i].wheel[1] > s[i].speed * 1.25f) spinTime += dt;
        }
        /* rupteur / bas régime (roue AR au sol) */
        if (s[i].contact[1] && !s[i].crashed && s[i].speed > 3) {
            if (lim > 0 && s[i].rpm >= lim * 0.98f) limTime += dt;
            if (s[i].thr > 0.85f) {
                fullTime += dt;
                if (b->maxRPM > 0 && s[i].gear >= 2 && s[i].rpm < b->maxRPM * 0.45f) bogTime += dt;
            }
            if (s[i].gear >= 1 && s[i].gear <= 6) { r->gearPct[(int)s[i].gear] += dt; gearT += dt; }
        }
        /* virages */
        if (ground && s[i].speed > 3 && fabsf(s[i].yawVel) > 25.0f) { cornerT += dt; cornerV += s[i].speed * dt; }
    }
    r->spinPct = accelTime > 1 ? 100.0f * spinTime / accelTime : 0;
    r->limiterPct = r->rideTime > 1 ? 100.0f * limTime / r->rideTime : 0;
    r->bogPct = fullTime > 1 ? 100.0f * bogTime / fullTime : 0;
    r->cornerSpeed = cornerT > 1 ? (float)(cornerV / cornerT) * 3.6f : -1;
    for (k = 1; k <= 6; k++) r->gearPct[k] = gearT > 0 ? 100.0f * r->gearPct[k] / gearT : 0;
}

void sl_analyze(const SLBuffer *b, const SLConfig *cfg, SLResult *r) {
    static Hist hRide[2], hStat[2], hRough[2], hBrake, hAccel;
    size_t i, n = b->n;
    int w;
    const SLSample *s = b->s;
    float *bumpT[2] = {NULL, NULL};
    size_t nb[2] = {0, 0};
    double sumPeak[2] = {0, 0}, sumOsc[2] = {0, 0}, sumRec[2] = {0, 0};
    int nLand = 0;
    float airStart = -1;
    char l[SL_RECO_LEN], sh[SL_RECO_LEN];
    const char *nmLong[2];

    nmLong[0] = TR("Fourche (AV)", "Fork (front)"); nmLong[1] = TR("Amortisseur (AR)", "Shock (rear)");
    memset(r, 0, sizeof(*r));
    r->next = -1;
    memset(hRide, 0, sizeof(hRide)); memset(hStat, 0, sizeof(hStat));
    memset(hRough, 0, sizeof(hRough)); memset(&hBrake, 0, sizeof(hBrake)); memset(&hAccel, 0, sizeof(hAccel));
    for (w = 0; w < 2; w++) {
        r->travel[w] = b->travel[w];
        r->calibrated[w] = b->cal[w];
        r->sagStatic[w] = -1; r->sagDyn[w] = -1;
    }
    if (n < 50) { r->score = -1; return; }

    /* détente totale = longueur max vue roue en l'air */
    for (w = 0; w < 2; w++) {
        int found = 0; float m = 0;
        for (i = 0; i < n; i++) {
            if (s[i].crashed) continue;
            if (!s[i].contact[w]) { if (!found || s[i].L[w] > m) m = s[i].L[w]; found = 1; }
        }
        if (!found) for (i = 0; i < n; i++) if (i == 0 || s[i].L[w] > m) m = s[i].L[w];
        r->Lext[w] = m;
        r->calibrated[w] = found;
    }

    /* 1) détection des bosses (pics d'enfoncement) */
    for (w = 0; w < 2; w++) {
        float lo = 2, hi = -1; int dir = 0; size_t cap = 1024;
        bumpT[w] = (float *)malloc(cap * sizeof(float));
        if (!bumpT[w]) continue;
        for (i = 0; i < n; i++) {
            float c;
            if (s[i].crashed || !s[i].contact[w]) { dir = 0; lo = 2; hi = -1; continue; }
            c = comp(r, w, s[i].L[w]);
            if (dir >= 0) {                       /* on monte vers un pic */
                if (c > hi) hi = c;
                if (lo > 1.5f) lo = c;
                if (c < lo) lo = c;
                if (hi - c > 0.04f && hi > -0.5f) {  /* pic passé */
                    if (hi - lo >= 0.08f) {
                        if (nb[w] == cap) { float *p; cap *= 2; p = (float *)realloc(bumpT[w], cap * sizeof(float)); if (!p) break; bumpT[w] = p; }
                        bumpT[w][nb[w]++] = s[i].t;
                    }
                    dir = -1; lo = c;
                }
            } else {                              /* on descend vers un creux */
                if (c < lo) lo = c;
                if (c - lo > 0.04f) { dir = 1; hi = c; }
            }
        }
    }

    /* 2) histogrammes */
    {
        size_t j0[2] = {0, 0}, j1[2] = {0, 0};
        int inBottom[2] = {0, 0};
        float lastBottom[2] = {-10, -10};
        for (i = 1; i < n; i++) {
            float dt = s[i].t - s[i - 1].t;
            int riding, stat;
            if (dt <= 0 || dt > 0.1f) continue;
            riding = !s[i].crashed && s[i].speed > 3.0f;
            stat = !s[i].crashed && s[i].speed < 0.3f && s[i].contact[0] && s[i].contact[1];
            if (riding) r->rideTime += dt;
            if (stat) r->staticTime += dt;
            for (w = 0; w < 2; w++) {
                float c = comp(r, w, s[i].L[w]);
                if (stat) h_add(&hStat[w], c, dt);
                if (riding && s[i].contact[w]) {
                    int rough;
                    h_add(&hRide[w], c, dt);
                    /* bosses dans les 1.5 s précédentes */
                    while (j1[w] < nb[w] && bumpT[w][j1[w]] <= s[i].t) j1[w]++;
                    while (j0[w] < j1[w] && bumpT[w][j0[w]] < s[i].t - 1.5f) j0[w]++;
                    rough = (j1[w] - j0[w]) >= 3;
                    if (rough) { h_add(&hRough[w], c, dt); if (w == 0) r->roughTime += dt; }
                    if (w == 0 && s[i].fbrk > 0.5f && s[i].speed > 5) h_add(&hBrake, c, dt);
                    if (w == 1 && s[i].thr > 0.8f && s[i].speed > 5) h_add(&hAccel, c, dt);
                }
                /* talonnages (front montant, 0.3 s mini entre deux) */
                if (!s[i].crashed && c >= cfg->bottomThr) {
                    if (!inBottom[w] && s[i].t - lastBottom[w] > 0.3f) r->bottoms[w]++;
                    inBottom[w] = 1; lastBottom[w] = s[i].t;
                } else if (c < cfg->bottomThr - 0.05f) inBottom[w] = 0;
                if (!s[i].crashed && c > r->maxUse[w] && s[i].speed > 1.0f) r->maxUse[w] = c;
            }
        }
    }
    for (w = 0; w < 2; w++) {
        r->sagDyn[w] = h_pct(&hRide[w], 0.5);
        r->p95[w] = h_pct(&hRide[w], 0.95);
        r->p99[w] = h_pct(&hRide[w], 0.99);
        if (r->staticTime >= 1.0f) r->sagStatic[w] = h_pct(&hStat[w], 0.5);
        r->packing[w] = (hRough[w].n > 2.0) ? h_pct(&hRough[w], 0.5) - r->sagDyn[w] : 0;
    }
    r->brakeDive = h_pct(&hBrake, 0.9);
    r->accelSquat = h_pct(&hAccel, 0.9);

    /* 3) réceptions de sauts */
    for (i = 1; i < n; i++) {
        int air = !s[i].contact[0] && !s[i].contact[1] && !s[i].crashed;
        if (air) { if (airStart < 0) airStart = s[i].t; continue; }
        if (airStart >= 0 && s[i].t - airStart >= 0.35f && !s[i].crashed) {
            size_t k, pk[2] = {i, i}, end;
            float pv[2] = {0, 0};
            int crash = 0;
            float t0 = s[i].t;
            for (k = i; k < n && s[k].t - t0 < 1.3f; k++) if (s[k].crashed) crash = 1;
            if (!crash) {
                nLand++;
                for (w = 0; w < 2; w++) {
                    int rev = 0, dir = 1; float ext = 0, recov = 1.0f;
                    for (k = i; k < n && s[k].t - t0 < 0.5f; k++) {
                        float c = comp(r, w, s[k].L[w]);
                        if (c > pv[w]) { pv[w] = c; pk[w] = k; }
                    }
                    sumPeak[w] += pv[w];
                    ext = pv[w];
                    end = pk[w];
                    for (k = pk[w]; k < n && s[k].t - s[pk[w]].t < 1.0f; k++) {
                        float c = comp(r, w, s[k].L[w]);
                        /* hystérésis : dir = 1 descente après pic, -1 remontée */
                        if (dir == 1) { if (c < ext) ext = c; else if (c - ext > 0.04f) { rev++; dir = -1; ext = c; } }
                        else { if (c > ext) ext = c; else if (ext - c > 0.04f) { rev++; dir = 1; ext = c; } }
                        end = k;
                    }
                    sumOsc[w] += rev;
                    /* temps de retour à l'assiette ±6 % */
                    if (r->sagDyn[w] >= 0) {
                        for (k = pk[w]; k <= end; k++) {
                            float c = comp(r, w, s[k].L[w]);
                            if (fabsf(c - r->sagDyn[w]) < 0.06f || c < r->sagDyn[w]) { recov = s[k].t - s[pk[w]].t; break; }
                        }
                    }
                    sumRec[w] += recov;
                }
            }
        }
        airStart = -1;
    }
    r->landings = nLand;
    for (w = 0; w < 2; w++) {
        r->landPeak[w] = nLand ? (float)(sumPeak[w] / nLand) : -1;
        r->osc[w] = nLand ? (float)(sumOsc[w] / nLand) : -1;
        r->recovery[w] = nLand ? (float)(sumRec[w] / nLand) : -1;
        free(bumpT[w]);
    }

    /* 4) diagnostic -> fiche de réglage (lignes de l'écran Garage) + conseils + score */
    {
        float pen = 0;
        int enough = r->rideTime >= 45.0f;
        int bottomBad[2], under[2], deep[2], springUp[2], springDown[2];
        float bRate[2], dev[2];

        for (w = 0; w < 2; w++) {
            bRate[w] = nLand ? (float)r->bottoms[w] / nLand : (float)r->bottoms[w];
            bottomBad[w] = r->bottoms[w] >= 2 && (bRate[w] > 0.15f || r->bottoms[w] >= 5);
            under[w] = enough && nLand >= 3 && r->maxUse[w] < cfg->usageMin && !bottomBad[w];
            /* s'enfonce beaucoup plus en roulant qu'à l'arrêt = ressort trop mou caché par la précharge */
            deep[w] = r->sagStatic[w] >= 0 && r->sagDyn[w] >= 0 && r->sagDyn[w] - r->sagStatic[w] > (w ? 0.12f : 0.10f);
            dev[w] = r->sagStatic[w] >= 0 ? r->sagStatic[w] - cfg->sagTarget[w] : 0;
            /* ressort plus dur seulement si la moto s'enfonce : si le sag est déjà trop petit,
               un ressort plus dur l'aggraverait -> on passe par la compression haute vitesse */
            springUp[w] = ((bottomBad[w] && (bRate[w] > 0.30f || deep[w] || dev[w] > cfg->sagTol)) || dev[w] > 0.08f)
                          && !(r->sagStatic[w] >= 0 && dev[w] < -cfg->sagTol && !deep[w]);
            springDown[w] = !bottomBad[w] && !deep[w] && dev[w] < -0.08f && (under[w] || !enough);
        }

        if (!r->calibrated[0] || !r->calibrated[1])
            add_reco(r, 1, TR("Calibration incomplète : fais au moins un saut pour mesurer la détente totale.", "Calibration incomplete: do at least one jump to measure full extension."), TR("Fais un saut pour calibrer", "Jump once to calibrate"));
        if (!enough)
            add_reco(r, 1, TR("Roule au moins 1 minute (idéalement 3-4 tours) pour une analyse fiable.", "Ride at least 1 minute (ideally 3-4 laps) for a reliable analysis."), TR("Roule encore pour l'analyse", "Keep riding for the analysis"));
        if (r->sagStatic[0] < 0)
            add_reco(r, 1, TR("Sag non mesuré : reste 2-3 s arrêté sur le plat, moto droite.", "Sag not measured: stay still 2-3 s on flat ground, bike upright."), TR("Arrete-toi 3s pour mesurer le sag", "Stop 3 s to measure sag"));

        /* ---- ressorts ---- */
        for (w = 0; w < 2; w++) {
            int fs = w ? SL_F_SHOCK_SPRING : SL_F_FORK_SPRING, fp = w ? SL_F_SHOCK_PRE : SL_F_FORK_PRE;
            float step = w ? (bRate[w] > 0.4f || dev[w] > 0.10f ? 3.0f : 2.0f) : (bRate[w] > 0.4f || dev[w] > 0.10f ? 0.3f : 0.2f);
            if (springUp[w]) {
                snprintf(r->field[fs], SL_FIELD_LEN, TR("+%.1f N/mm  (ressort plus dur)", "+%.1f N/mm  (stiffer spring)"), step); setd(r, fs, step, 1, TR("ressort plus dur", "stiffer spring"));
                r->fieldPrio[fs] = bottomBad[w] ? 100 : 90;
                snprintf(r->field[fp], SL_FIELD_LEN, TR("à réajuster APRÈS le ressort -> sag %.0f %%", "readjust AFTER the spring -> sag %.0f %%"), cfg->sagTarget[w] * 100); setd(r, fp, 0, 2, w ? TR("après le ressort, sag 33 %", "after the spring, sag 33 %") : TR("après le ressort, sag 22 %", "after the spring, sag 22 %"));
                r->fieldPrio[fp] = 10;
                snprintf(l, sizeof l, TR("%s trop mou : %s%s -> Ressort +%.1f N/mm, puis réajuste la précharge pour revenir à %.0f %% de sag.", "%s too soft: %s%s -> Spring +%.1f N/mm, then readjust preload back to %.0f %% sag."),
                         nmLong[w],
                         bottomBad[w] ? TR("talonne souvent", "bottoms out often") : TR("sag trop grand", "sag too big"),
                         deep[w] ? TR(", et s'enfonce beaucoup plus en roulant qu'à l'arrêt", ", and sits much deeper when riding than when stopped") : "",
                         step, cfg->sagTarget[w] * 100);
                snprintf(sh, sizeof sh, TR("%s Ressort +%.1f N/mm", "%s Spring +%.1f N/mm"), w ? TR("Amort.", "Shock") : TR("Fourche", "Fork"), step);
                add_reco(r, 3, l, sh);
            } else if (springDown[w]) {
                snprintf(r->field[fs], SL_FIELD_LEN, TR("-%.1f N/mm  (ressort plus souple)", "-%.1f N/mm  (softer spring)"), step); setd(r, fs, -step, 1, TR("ressort plus souple", "softer spring"));
                r->fieldPrio[fs] = 80;
                snprintf(r->field[fp], SL_FIELD_LEN, TR("à réajuster APRÈS le ressort -> sag %.0f %%", "readjust AFTER the spring -> sag %.0f %%"), cfg->sagTarget[w] * 100); setd(r, fp, 0, 2, w ? TR("après le ressort, sag 33 %", "after the spring, sag 33 %") : TR("après le ressort, sag 22 %", "after the spring, sag 22 %"));
                r->fieldPrio[fp] = 10;
                snprintf(l, sizeof l, TR("%s trop dur : sag %.0f %% (cible %.0f %%) -> Ressort -%.1f N/mm.", "%s too stiff: sag %.0f %% (target %.0f %%) -> Spring -%.1f N/mm."), nmLong[w], r->sagStatic[w] * 100, cfg->sagTarget[w] * 100, step);
                snprintf(sh, sizeof sh, TR("%s Ressort -%.1f N/mm", "%s Spring -%.1f N/mm"), w ? TR("Amort.", "Shock") : TR("Fourche", "Fork"), step);
                add_reco(r, 2, l, sh);
            } else if (r->sagStatic[w] >= 0 && fabsf(dev[w]) > cfg->sagTol) {
                if (dev[w] > 0) {
                    snprintf(r->field[fp], SL_FIELD_LEN, TR("+2 mm  (moto plus haute)", "+2 mm  (bike sits higher)")); setd(r, fp, 2, 1, TR("moto plus haute", "sits higher"));
                    r->fieldPrio[fp] = 70;
                    snprintf(l, sizeof l, TR("%s : sag %.0f %% (cible %.0f %%) -> Précharge +2 mm.", "%s: sag %.0f %% (target %.0f %%) -> Preload +2 mm."), nmLong[w], r->sagStatic[w] * 100, cfg->sagTarget[w] * 100);
                    snprintf(sh, sizeof sh, TR("%s Precharge +2 mm", "%s Preload +2 mm"), w ? TR("Amort.", "Shock") : TR("Fourche", "Fork"));
                    add_reco(r, 2, l, sh);
                } else if (!bottomBad[w] && !deep[w]) {  /* jamais baisser si ça talonne / s'enfonce */
                    snprintf(r->field[fp], SL_FIELD_LEN, TR("-2 mm  (moto plus basse)", "-2 mm  (bike sits lower)")); setd(r, fp, -2, 1, TR("moto plus basse", "sits lower"));
                    r->fieldPrio[fp] = 70;
                    snprintf(l, sizeof l, TR("%s : sag %.0f %% (cible %.0f %%) -> Précharge -2 mm.", "%s: sag %.0f %% (target %.0f %%) -> Preload -2 mm."), nmLong[w], r->sagStatic[w] * 100, cfg->sagTarget[w] * 100);
                    snprintf(sh, sizeof sh, TR("%s Precharge -2 mm", "%s Preload -2 mm"), w ? TR("Amort.", "Shock") : TR("Fourche", "Fork"));
                    add_reco(r, 2, l, sh);
                }
                pen += fminf(15.0f, (fabsf(dev[w]) - cfg->sagTol) * 150.0f);
            }
            if (bottomBad[w]) pen += fminf(25.0f, 60.0f * bRate[w]);
        }

        /* ---- compressions (dans le jeu : chiffre PLUS PETIT = PLUS DUR) ---- */
        if (bottomBad[0] || r->brakeDive > 0.82f) {
            snprintf(r->field[SL_F_FORK_COMP], SL_FIELD_LEN, TR("-2 clics  (chiffre plus petit = plus dur)", "-2 clicks  (smaller number = stiffer)")); setd(r, SL_F_FORK_COMP, -2, 1, TR("plus dur", "stiffer"));
            r->fieldPrio[SL_F_FORK_COMP] = bottomBad[0] ? 85 : 40;
            snprintf(l, sizeof l, TR("Fourche : %s -> Compression 2 clics en MOINS (ex. 12 -> 10).", "Fork: %s -> Compression 2 clicks LESS (e.g. 12 -> 10)."),
                     bottomBad[0] ? TR("talonne", "bottoms out") : TR("plonge trop au freinage", "dives too much under braking"));
            if (bottomBad[0]) snprintf(l + strlen(l), sizeof l - strlen(l), TR(" (%d talonnages / %d sauts)", " (%d bottom-outs / %d jumps)"), r->bottoms[0], nLand);
            add_reco(r, bottomBad[0] ? 3 : 1, l, TR("Fourche Compression -2 clics (+dur)", "Fork Compression -2 clicks (stiffer)"));
            if (r->brakeDive > 0.82f) pen += 5;
        } else if (under[0]) {
            snprintf(r->field[SL_F_FORK_COMP], SL_FIELD_LEN, TR("+2 clics  (chiffre plus grand = plus souple)", "+2 clicks  (bigger number = softer)")); setd(r, SL_F_FORK_COMP, 2, 1, TR("plus souple", "softer"));
            r->fieldPrio[SL_F_FORK_COMP] = 60;
            snprintf(l, sizeof l, TR("Fourche : n'utilise que %.0f %% de sa course -> trop dure. Compression 2 clics en PLUS.", "Fork: only uses %.0f %% of its travel -> too stiff. Compression 2 clicks MORE."), r->maxUse[0] * 100);
            add_reco(r, 2, l, TR("Fourche Compression +2 clics (+souple)", "Fork Compression +2 clicks (softer)"));
            pen += fminf(20.0f, (cfg->usageMin - r->maxUse[0]) * 100.0f);
        }
        if (bottomBad[1]) {
            snprintf(r->field[SL_F_SHOCK_HSC], SL_FIELD_LEN, TR("-1/4 tour  (moins de tours = plus dur)", "-1/4 turn  (fewer turns = stiffer)")); setd(r, SL_F_SHOCK_HSC, -1, 1, TR("plus dur aux sauts", "stiffer on jumps"));
            r->fieldPrio[SL_F_SHOCK_HSC] = 88;
            snprintf(l, sizeof l, TR("Amortisseur : talonne aux réceptions (%d / %d sauts) -> Comp. HV en tours (compression haute vitesse) 1/4 de tour en MOINS (ex. 1-3/4 -> 1-1/2).", "Shock: bottoms out on landings (%d / %d jumps) -> High speed compression (turns) 1/4 turn LESS (e.g. 1-3/4 -> 1-1/2)."), r->bottoms[1], nLand);
            add_reco(r, 3, l, TR("Amort. Comp. HV -1/4 tour (+dur)", "Shock HS comp. -1/4 turn (stiffer)"));
        } else if (under[1]) {
            snprintf(r->field[SL_F_SHOCK_HSC], SL_FIELD_LEN, TR("+1/4 tour  (plus de tours = plus souple)", "+1/4 turn  (more turns = softer)")); setd(r, SL_F_SHOCK_HSC, 1, 1, TR("plus souple aux sauts", "softer on jumps"));
            r->fieldPrio[SL_F_SHOCK_HSC] = 60;
            snprintf(l, sizeof l, TR("Amortisseur : n'utilise que %.0f %% de sa course -> trop dur. Comp. HV (tours) 1/4 de tour en PLUS.", "Shock: only uses %.0f %% of its travel -> too stiff. High speed compression 1/4 turn MORE."), r->maxUse[1] * 100);
            add_reco(r, 2, l, TR("Amort. Comp. HV +1/4 tour (+souple)", "Shock HS comp. +1/4 turn (softer)"));
            pen += fminf(20.0f, (cfg->usageMin - r->maxUse[1]) * 100.0f);
        }
        if (r->accelSquat > 0.75f || deep[1]) {
            snprintf(r->field[SL_F_SHOCK_LSC], SL_FIELD_LEN, TR("-2 clics  (chiffre plus petit = plus dur)", "-2 clicks  (smaller number = stiffer)")); setd(r, SL_F_SHOCK_LSC, -2, 1, TR("plus dur", "stiffer"));
            r->fieldPrio[SL_F_SHOCK_LSC] = 50;
            snprintf(l, sizeof l, TR("Amortisseur : s'écrase à l'accélération / en roulant -> Comp. BV (compression basse vitesse) 2 clics en MOINS (ex. 13 -> 11).", "Shock: squats under acceleration / when riding -> Low speed compression 2 clicks LESS (e.g. 13 -> 11)."));
            add_reco(r, 1, l, TR("Amort. Comp. BV -2 clics (+dur)", "Shock LS comp. -2 clicks (stiffer)"));
            pen += 5;
        }

        /* ---- détentes (Rebond : chiffre plus petit = retour plus freiné) ---- */
        for (w = 0; w < 2; w++) {
            int fr_ = w ? SL_F_SHOCK_REB : SL_F_FORK_REB;
            if (nLand >= 3 && r->osc[w] >= 2.0f) {
                snprintf(r->field[fr_], SL_FIELD_LEN, TR("-2 clics  (freine le retour)", "-2 clicks  (slows the rebound)")); setd(r, fr_, -2, 1, TR("freine le retour", "slows the rebound"));
                r->fieldPrio[fr_] = 30;
                snprintf(l, sizeof l, TR("%s : rebondit après les réceptions (%.1f oscillations) -> Rebond 2 clics en MOINS. À faire après les compressions.", "%s: bounces after landings (%.1f oscillations) -> Rebound 2 clicks LESS. Do it after the compressions."), nmLong[w], r->osc[w]);
                snprintf(sh, sizeof sh, TR("%s Rebond -2 clics", "%s Rebound -2 clicks"), w ? TR("Amort.", "Shock") : TR("Fourche", "Fork"));
                add_reco(r, 2, l, sh);
                pen += fminf(15.0f, (r->osc[w] - 1.3f) * 15.0f);
            } else if ((nLand >= 3 && r->recovery[w] > 0.7f) || (r->roughTime > 5.0f && r->packing[w] > 0.15f)) {
                snprintf(r->field[fr_], SL_FIELD_LEN, TR("+2 clics  (retour plus rapide)", "+2 clicks  (faster rebound)")); setd(r, fr_, 2, 1, TR("retour plus rapide", "faster rebound"));
                r->fieldPrio[fr_] = 30;
                snprintf(l, sizeof l, TR("%s : reste enfoncée (%s) -> Rebond 2 clics en PLUS.", "%s: stays compressed (%s) -> Rebound 2 clicks MORE."), nmLong[w],
                         r->packing[w] > 0.15f ? TR("s'écrase dans les bosses en série", "packs down in successive bumps") : TR("remonte lentement après les sauts", "comes back up slowly after jumps"));
                snprintf(sh, sizeof sh, TR("%s Rebond +2 clics", "%s Rebound +2 clicks"), w ? TR("Amort.", "Shock") : TR("Fourche", "Fork"));
                add_reco(r, 2, l, sh);
                pen += fminf(15.0f, fmaxf(0.0f, r->packing[w] - 0.1f) * 80.0f + fmaxf(0.0f, r->recovery[w] - 0.6f) * 20.0f);
            }
        }

        /* ---- moteur / géométrie (priorité < suspensions : on règle les suspensions d'abord) ---- */
        analyze_engine(b, r);
        {
            float shakePct = r->fastTime > 5 ? 100.0f * r->shakeTime / r->fastTime : 0;
            int susOk = 1;
            for (i = 0; i < SL_F_N; i++) if (r->fieldPrio[i] >= 50) susOk = 0;
            if (shakePct > 3.0f) {
                snprintf(r->field[SL_F_FORK_HEIGHT], SL_FIELD_LEN, TR("-2 mm  (avant plus haut = plus stable)", "-2 mm  (front higher = more stable)")); setd(r, SL_F_FORK_HEIGHT, -2, 1, TR("plus stable", "more stable"));
                r->fieldPrio[SL_F_FORK_HEIGHT] = 45;
                snprintf(l, sizeof l, TR("Guidonnage à haute vitesse (%.0f %% du temps au-dessus de 54 km/h) -> Autres > Hauteur de fourche -2 mm. Si ça continue : Décalage de fourche plus petit ou bras oscillant plus long.", "Headshake at high speed (%.0f %% of the time above 54 km/h) -> Other > Fork height -2 mm. If it continues: smaller fork offset or longer swingarm."), shakePct);
                add_reco(r, 2, l, TR("Guidonnage : Hauteur fourche -2 mm", "Headshake: Fork height -2 mm"));
                pen += fminf(10.0f, shakePct);
            }
            if (r->wheelies >= 4 || r->spinPct > 12.0f) {
                if (r->spinPct > 12.0f) {
                    snprintf(r->field[SL_F_MAPPING], SL_FIELD_LEN, TR("plus doux  (moins de patinage)", "smoother  (less wheel spin)")); setd(r, SL_F_MAPPING, 0, 2, TR("plus doux : moins de patinage", "smoother: less wheel spin"));
                    r->fieldPrio[SL_F_MAPPING] = 42;
                    snprintf(l, sizeof l, TR("La roue arrière patine %.0f %% du temps à l'accélération -> Autres > Mapping plus doux.", "Rear wheel spins %.0f %% of the time under acceleration -> Other > smoother Mapping."), r->spinPct);
                    add_reco(r, 2, l, TR("Patinage : Mapping plus doux", "Wheel spin: smoother Mapping"));
                }
                snprintf(r->field[SL_F_SWINGARM], SL_FIELD_LEN, TR("+1  (bras plus long : motricité, moins de wheeling)", "+1  (longer swingarm: traction, fewer wheelies)")); setd(r, SL_F_SWINGARM, 1, 1, TR("plus long : motricité", "longer: traction"));
                r->fieldPrio[SL_F_SWINGARM] = r->wheelies >= 4 ? 44 : 38;
                if (r->wheelies >= 4) {
                    snprintf(l, sizeof l, TR("La moto se cabre %d fois à l'accélération -> Autres > Longueur du bras oscillant +1 (vérifie que le chiffre plus grand = plus long)%s.", "The bike wheelies %d times under acceleration -> Other > Swingarm length +1 (check that a bigger number = longer)%s."), r->wheelies, r->spinPct > 12 ? "" : TR(", ou mapping plus doux", ", or smoother mapping"));
                    add_reco(r, 2, l, TR("Wheeling : bras oscillant +1", "Wheelies: swingarm +1"));
                }
                pen += fminf(8.0f, r->wheelies * 1.0f) + fminf(8.0f, fmaxf(0.0f, r->spinPct - 12.0f) * 0.5f);
            }
            if (r->limiterPct > 3.0f) {
                snprintf(r->field[SL_F_GEARING], SL_FIELD_LEN, TR("plus long  (couronne -1 dent)", "longer  (sprocket -1 tooth)")); setd(r, SL_F_GEARING, -1, 1, TR("rapport plus long", "longer gearing"));
                r->fieldPrio[SL_F_GEARING] = 35;
                snprintf(l, sizeof l, TR("Moteur au rupteur %.0f %% du temps -> Transmission : rapport final plus long (couronne -1 dent), ou passe le rapport plus tôt.", "Engine on the rev limiter %.0f %% of the time -> Gearing: longer final drive (sprocket -1 tooth), or shift up earlier."), r->limiterPct);
                add_reco(r, 1, l, TR("Rupteur : couronne -1 dent", "Limiter: sprocket -1 tooth"));
                pen += fminf(6.0f, r->limiterPct);
            } else if (r->bogPct > 15.0f) {
                snprintf(r->field[SL_F_GEARING], SL_FIELD_LEN, TR("plus court  (couronne +1 dent)", "shorter  (sprocket +1 tooth)")); setd(r, SL_F_GEARING, 1, 1, TR("rapport plus court", "shorter gearing"));
                r->fieldPrio[SL_F_GEARING] = 35;
                snprintf(l, sizeof l, TR("Plein gaz à bas régime %.0f %% du temps (le moteur peine) -> Transmission : couronne +1 dent, ou rétrograde plus tôt.", "Full throttle at low rpm %.0f %% of the time (engine bogs) -> Gearing: sprocket +1 tooth, or shift down earlier."), r->bogPct);
                add_reco(r, 1, l, TR("Moteur peine : couronne +1 dent", "Engine bogs: sprocket +1 tooth"));
                pen += fminf(6.0f, (r->bogPct - 15.0f) * 0.3f);
            }
            /* moto saine et stable : on peut gagner en virage */
            if (susOk && shakePct < 1.0f && r->fastTime > 20 && r->field[SL_F_FORK_HEIGHT][0] == 0) {
                snprintf(r->field[SL_F_FORK_HEIGHT], SL_FIELD_LEN, TR("+2 mm  (essai : tourne plus court)", "+2 mm  (try: tighter turning)")); setd(r, SL_F_FORK_HEIGHT, 2, 1, TR("essai : tourne plus court", "try: tighter turning"));
                r->fieldPrio[SL_F_FORK_HEIGHT] = 15;
                add_reco(r, 1, TR("Moto stable, pas de guidonnage -> essai possible : Autres > Hauteur de fourche +2 mm pour tourner plus court. Compare la vitesse en virage et le chrono.", "Bike is stable, no headshake -> you can try: Other > Fork height +2 mm to turn tighter. Compare corner speed and lap time."),
                         TR("Stable : essai Hauteur fourche +2", "Stable: try Fork height +2"));
            }
        }

        /* prochain test = la ligne la plus prioritaire */
        r->next = -1;
        for (i = 0; i < SL_F_N; i++) if (r->fieldPrio[i] > 0 && (r->next < 0 || r->fieldPrio[i] > r->fieldPrio[r->next])) r->next = (int)i;

        if (r->next < 0 && enough && r->calibrated[0] && r->calibrated[1])
            add_reco(r, 0, TR("Rien de majeur à corriger : réglage équilibré. Compare maintenant le chrono avec une variante (±2 clics).", "Nothing major to fix: balanced setup. Now compare lap times with a variant (±2 clicks)."),
                     TR("Reglage OK - teste une variante", "Setup OK - try a variant"));
        r->score = 100.0f - pen;
        if (r->score < 0) r->score = 0;
        if (r->score > 100) r->score = 100;
    }
}

void sl_add_reco(SLResult *r, int sev, const char *lng, const char *shrt) { add_reco(r, sev, lng, shrt); }
void sl_pick_next(SLResult *r) {
    int i;
    r->next = -1;
    for (i = 0; i < SL_F_N; i++) if (r->fieldPrio[i] > 0 && r->kind[i] && (r->next < 0 || r->fieldPrio[i] > r->fieldPrio[r->next])) r->next = i;
}

static void setd(SLResult *r, int k, float d, int kind, const char *why) {
    r->delta[k] = d; r->kind[k] = kind;
    snprintf(r->why[k], sizeof r->why[k], "%s", why);
}

const char *sl_field_label(int f) {
    static const char *lab[SL_F_N] = {
        "Fourche     > Ressort",
        "Fourche     > Compression (clics)",
        "Fourche     > Rebond",
        "Fourche     > Precharge",
        "Fourche     > Diametre",
        "Amortisseur > Ressort",
        "Amortisseur > Comp. BV  (en clics : compression basse vitesse)",
        "Amortisseur > Comp. HV  (en tours : compression haute vitesse)",
        "Amortisseur > Rebond",
        "Amortisseur > Precharge",
        "Autres      > Decalage de fourche",
        "Autres      > Hauteur de fourche",
        "Autres      > Longueur du bras oscillant",
        "Autres      > Longueur de tige",
        "Autres      > Mapping",
        "Transmission> Couronne"
    };
    static const char *labEn[SL_F_N] = {
        "Fork        > Spring",
        "Fork        > Compression (clicks)",
        "Fork        > Rebound",
        "Fork        > Preload",
        "Fork        > Diameter",
        "Shock       > Spring",
        "Shock       > Low speed compression (clicks)",
        "Shock       > High speed compression (turns)",
        "Shock       > Rebound",
        "Shock       > Preload",
        "Other       > Fork offset",
        "Other       > Fork height",
        "Other       > Swingarm length",
        "Other       > Rod length",
        "Other       > Mapping",
        "Gearing     > Rear sprocket"
    };
    if (sl_lang) return (f >= 0 && f < SL_F_N) ? sl_tr(lab[f], labEn[f]) : "";
    return (f >= 0 && f < SL_F_N) ? lab[f] : "";
}
