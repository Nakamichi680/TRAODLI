#pragma once


/*------------------------------------------------------------------------------------------------------------------
Triangle strip unico di una lista di triangoli (CHR e ZONE).
triangles: 3 indici per triangolo nell'orientamento di Maya (a, b, c); i triangoli degeneri vanno gia' tolti.
strip: indici da scrivere ad un offset pari dell'elemento. Decodifica (Calculate_Faces di TRAODLE): il triangolo i
dello strip (indici s[i], s[i+1], s[i+2], saltati se due sono uguali) e' la faccia Maya (s[i+2], s[i+1], s[i]) se i e'
pari, (s[i], s[i+1], s[i+2]) se e' dispari.
Lo Striper accetta solo mesh manifold (ogni lato condiviso da al massimo 2 triangoli): se fallisce, i triangoli
vengono divisi in gruppi manifold (e, se serve, in gruppi piu' piccoli fino al singolo triangolo), ogni gruppo
diventa uno strip e gli strip vengono uniti con triangoli degeneri rispettando la parita'. Il risultato viene sempre
verificato: false se lo strip non riproduce esattamente i triangoli (l'elemento va scritto come lista).
------------------------------------------------------------------------------------------------------------------*/
bool MA_StripTriangles (const vector <unsigned int> &triangles, vector <unsigned int> &strip);
