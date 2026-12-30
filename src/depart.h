// MXB Race Team - 3.2 : le vrai chemin du départ arrêté (de la grille jusqu'à la trajectoire du tour)
// Sur beaucoup de pistes la grille est à côté du tracé du tour : la ligne droite du départ passe ailleurs.
// On enregistre le chemin roulé par le joueur depuis la grille jusqu'à ce qu'il rejoigne le tracé, et les
// pilotes virtuels le suivent au lieu de couper vers le tracé. Gardé par piste dans un fichier.
// Pur (sans Windows) : testé dans tests/tests.cpp. Licence GPL-3.0, auteur cross6200.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace depart {

constexpr int MAX = 1500;           // points, 1 m d'écart : 1,5 km au plus
constexpr float PAS = 1.0f;

class Chemin
{
public:
	void debut(float x, float y, float z, float cap)
	{
		m_n = 0; m_long = 0.0f; m_joint = false; m_fJ = 0.0f; m_cap = cap;
		ajouterPoint(x, y, z);
	}
	void vider() { m_n = 0; m_long = 0.0f; m_joint = false; }
	// Un point roulé (gardé tous les mètres)
	void ajouter(float x, float y, float z)
	{
		if (m_n == 0 || m_joint || m_n >= MAX || !std::isfinite(x) || !std::isfinite(z)) return;
		const float dx = x - m_x[m_n - 1], dz = z - m_z[m_n - 1], d = std::sqrt(dx * dx + dz * dz);
		if (d < PAS) return;
		if (d > 30.0f) return;   // téléporté : ignoré
		m_long += d; ajouterPoint(x, y, z);
	}
	// Le joueur a rejoint le tracé à la fraction fJ (depuis la ligne)
	void joindre(float fJ) { if (m_n >= 2) { m_joint = true; m_fJ = fJ - std::floor(fJ); } }
	bool joint() const { return m_joint; }
	float fJ() const { return m_fJ; }
	float longueur() const { return m_long; }
	int nombre() const { return m_n; }
	float cap() const { return m_cap; }
	// Position à d mètres de la grille (au-delà de la fin : tout droit dans le dernier sens)
	void position(float d, float& x, float& y, float& z, float& dx, float& dz) const
	{
		if (m_n == 0) { x = y = z = 0.0f; dx = 0.0f; dz = 1.0f; return; }
		if (m_n == 1 || d <= 0.0f) {
			dx = std::sin(m_cap); dz = std::cos(m_cap);
			if (m_n >= 2) direction(0, dx, dz);
			const float e = std::max(0.0f, d);
			x = m_x[0] + dx * e; y = m_y[0]; z = m_z[0] + dz * e; return;
		}
		// segment qui contient d
		float cumul = 0.0f;
		for (int i = 0; i + 1 < m_n; ++i) {
			const float sx = m_x[i + 1] - m_x[i], sz = m_z[i + 1] - m_z[i], l = std::sqrt(sx * sx + sz * sz);
			if (cumul + l >= d) {
				const float a = l > 1e-4f ? (d - cumul) / l : 0.0f;
				x = m_x[i] + sx * a; y = m_y[i] + (m_y[i + 1] - m_y[i]) * a; z = m_z[i] + sz * a;
				direction(i, dx, dz); return;
			}
			cumul += l;
		}
		direction(m_n - 2, dx, dz);
		const float e = d - cumul;
		x = m_x[m_n - 1] + dx * e; y = m_y[m_n - 1]; z = m_z[m_n - 1] + dz * e;
	}
	// Décalage d'une nouvelle grille par rapport à la grille enregistrée : en avant, sur le côté (droite > 0)
	void ecartGrille(float x, float z, float& avant, float& cote) const
	{
		float dx, dz; if (m_n >= 2) direction(0, dx, dz); else { dx = std::sin(m_cap); dz = std::cos(m_cap); }
		const float rx = x - m_x[0], rz = z - m_z[0];
		avant = rx * dx + rz * dz; cote = rx * dz - rz * dx;
	}
	bool ecrire(const char* chemin) const
	{
		if (!m_joint || m_n < 2) return false;
		FILE* f = std::fopen(chemin, "w");
		if (!f) return false;
		std::fprintf(f, "MXBRT-DEPART 1 %d %.5f %.4f\n", m_n, m_fJ, m_cap);
		for (int i = 0; i < m_n; ++i) std::fprintf(f, "%.2f %.2f %.2f\n", m_x[i], m_y[i], m_z[i]);
		const bool ok = std::fclose(f) == 0;
		return ok;
	}
	bool lire(const char* chemin)
	{
		FILE* f = std::fopen(chemin, "r");
		if (!f) return false;
		int v = 0, n = 0; float fj = 0.0f, cap = 0.0f;
		bool ok = std::fscanf(f, "MXBRT-DEPART %d %d %f %f", &v, &n, &fj, &cap) == 4 && v == 1 && n >= 2 && n <= MAX && fj >= 0.0f && fj <= 1.0f;
		static float x[MAX], y[MAX], z[MAX];
		for (int i = 0; ok && i < n; ++i) ok = std::fscanf(f, "%f %f %f", &x[i], &y[i], &z[i]) == 3 && std::isfinite(x[i]) && std::isfinite(y[i]) && std::isfinite(z[i]);
		std::fclose(f);
		if (!ok) return false;
		m_n = 0; m_long = 0.0f; m_cap = cap;
		for (int i = 0; i < n; ++i) {
			if (i) m_long += std::sqrt((x[i] - x[i - 1]) * (x[i] - x[i - 1]) + (z[i] - z[i - 1]) * (z[i] - z[i - 1]));
			ajouterPoint(x[i], y[i], z[i]);
		}
		m_joint = true; m_fJ = fj;
		return true;
	}

private:
	void ajouterPoint(float x, float y, float z) { m_x[m_n] = x; m_y[m_n] = y; m_z[m_n] = z; ++m_n; }
	// Sens du chemin vers le point i, lissé sur quelques mètres
	void direction(int i, float& dx, float& dz) const
	{
		const int a = std::max(0, i - 3), b = std::min(m_n - 1, std::max(i + 4, a + 1));
		dx = m_x[b] - m_x[a]; dz = m_z[b] - m_z[a];
		const float l = std::sqrt(dx * dx + dz * dz);
		if (l > 1e-3f) { dx /= l; dz /= l; } else { dx = std::sin(m_cap); dz = std::cos(m_cap); }
	}
	float m_x[MAX] = {}, m_y[MAX] = {}, m_z[MAX] = {};
	int m_n = 0;
	float m_long = 0.0f, m_fJ = 0.0f, m_cap = 0.0f;
	bool m_joint = false;
};

} // namespace depart
