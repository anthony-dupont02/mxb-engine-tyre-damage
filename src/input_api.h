// ============================================================================
// input_api.h - Interface des plugins d'entrée PiBoSo (.dli), version 4
//
// Structures : fichier officiel input_int.c de PiBoSo (Kart Racing Pro).
// Version 4, valeurs de retour et façon de remplir les champs : relevées sur
// le plugin officiel de MX Bikes (plugins\xinput64.dli) :
//   - Version() retourne 4
//   - GetControllerInfo / GetControllerData / SetControllerRumble : 0 = succès, 1 = échec
//   - manettes "XInput 1" à "XInput 4", m_iID = emplacement + 1
//   - 4 axes (sticks, -32768..32767, centre 0), 2 curseurs (gâchettes, max 255),
//     10 boutons (valeur 1 = appuyé), 1 croix (POV)
//   - POV : 0 = relâchée, sinon angle en centièmes de degré + 1 (haut = 1, droite = 9001)
// ============================================================================
#pragma once

extern "C" {

	typedef struct
	{
		char m_szName[100];
		char m_szUUID[37];                 /* identifiant unique universel */
		int m_iID;                         /* identifiant interne unique */
		char m_iNumAxis;                   /* nombre d'axes */
		short m_aaiAxisRange[6][3];        /* min, max et centre de chaque axe */
		char m_iNumSliders;                /* nombre de curseurs */
		short m_aiSliderRange[6];          /* max de chaque curseur */
		char m_iNumButtons;                /* nombre de boutons */
		char m_iNumPOV;                    /* nombre de croix directionnelles */
		char m_iNumDials;                  /* nombre de molettes */
		char m_aiDialRange[8];             /* max de chaque molette */
	} SControllerInfo_t;

	typedef struct
	{
		short m_aiAxis[6];
		short m_aiSlider[6];
		char m_aiButton[32];
		unsigned short m_aiPOV[2];
		char m_aiDial[8];
	} SControllerData_t;

#ifndef INPUT_API_STRUCTURES_SEULEMENT
	__declspec(dllexport) int Version();
	__declspec(dllexport) int Startup();          /* 0 = plugin activé */
	__declspec(dllexport) void Shutdown();
	__declspec(dllexport) void Update();          /* chaque image */
	__declspec(dllexport) int GetNumControllers();
	__declspec(dllexport) int GetControllerInfo(int _iIndex, SControllerInfo_t* _psInfo);
	__declspec(dllexport) int GetControllerData(int _iID, SControllerData_t* _psData);
	__declspec(dllexport) int SetControllerRumble(int _iID, float _fLeft, float _fRight);
#endif
}

static_assert(sizeof(SControllerInfo_t) == 0xD0, "taille SControllerInfo_t differente du jeu");
static_assert(sizeof(SControllerData_t) == 0x44, "taille SControllerData_t differente du jeu");
