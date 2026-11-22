/*------------------------------------------------------------------------------------------------------------------
Portale tra due stanze a contatto, creato dal Level Editor (Add new node e Auto-generate portals; TRAODLI non crea portali: TRAODLE esporta tutti i
portali dell'RMX come sono: decisione dell'utente).
I box delle stanze sono allineati agli assi e non si sovrappongono (tranne le stanze flip, che non hanno portali): due
stanze i cui box si toccano su una faccia, con un'area di contatto, hanno un portale per verso (tutti gli originali
tranne PARIS1, modificato). Il portale automatico e' il rettangolo di contatto: piano = faccia del box della stanza di
partenza, lati = intersezione dei due box sugli altri due assi; asse = faccia (0/1 = +-X, 2/3 = +-Y, 4/5 = +-Z, come
Unknown4 degli originali), vertici nell'ordine degli originali per ogni faccia. Riproduce al bit 646 dei 752 portali
degli originali completi; gli altri sono porte piu' piccole del contatto o box che non si toccano.
Il gioco (SYS_DRAW_CRP::Calculate) proietta il quad sullo schermo, aggiunge la stanza di destinazione se e' visibile
dalla stanza della telecamera e non legge l'asse: un portale piu' grande della porta fa solo disegnare di piu'.
------------------------------------------------------------------------------------------------------------------*/

#include "stdafx.h"
#include <cmath>
#include <cstring>
#include "TRAOD/RMX/RMX_Struct.h"


static const float RMX_PORTAL_CONTACT = 0.1f;		// Distanza massima tra le facce a contatto (negli originali fino a 0.025)


// Vero se i box a e b si toccano su una faccia con un'area di contatto; portal = portale da a verso la stanza dest
bool RMX_AutoPortal (const float aMin[3], const float aMax[3], const float bMin[3], const float bMax[3], uint32_t dest, RMX_PORTAL &portal)
{
	int axis = -1;
	for (int i = 0; i < 3; i++)
	{
		float lo = aMin[i] > bMin[i] ? aMin[i] : bMin[i], hi = aMax[i] < bMax[i] ? aMax[i] : bMax[i];
		if (fabsf(aMax[i] - bMin[i]) <= RMX_PORTAL_CONTACT || fabsf(aMin[i] - bMax[i]) <= RMX_PORTAL_CONTACT)
		{
			if (hi - lo > RMX_PORTAL_CONTACT || axis >= 0)		// Box sovrapposti su questo asse, oppure a contatto su uno spigolo
				return false;
			axis = 2 * i + (fabsf(aMax[i] - bMin[i]) <= RMX_PORTAL_CONTACT ? 0 : 1);
		}
		else if (hi - lo <= RMX_PORTAL_CONTACT)					// Separati, o contatto senza area
			return false;
	}
	if (axis < 0)												// Box sovrapposti
		return false;

	// Ordine dei vertici degli originali: per ogni faccia, L/H (minimo/massimo) sui due assi liberi in ordine X, Y, Z
	static const char *ORDER[6] = {"HHLHLLHL", "LHHHHLLL", "LHHHHLLL", "HHLHLLHL", "LLHLHHLH", "HLLLLHHH"};
	int f = axis / 2, free[2] = {f == 0 ? 1 : 0, f == 2 ? 1 : 2};
	memset(&portal, 0, sizeof(portal));
	portal.Unknown1 = 3;
	portal.Unknown2 = 1;
	portal.DestRoom = dest;
	portal.Unknown4 = (uint32_t)axis;
	float *v[4] = {&portal.v0_X, &portal.v1_X, &portal.v2_X, &portal.v3_X};
	for (int k = 0; k < 4; k++)
	{
		v[k][f] = axis & 1 ? aMin[f] : aMax[f];
		for (int j = 0; j < 2; j++)
		{
			int i = free[j];
			v[k][i] = ORDER[axis][2 * k + j] == 'L' ? (aMin[i] > bMin[i] ? aMin[i] : bMin[i]) : (aMax[i] < bMax[i] ? aMax[i] : bMax[i]);
		}
	}
	return true;
}

