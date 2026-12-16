# TauPatch — patch communautaire pour Dead Space 3 (PC)

Date : 2026-12-16
Statut : en attente de validation

## Intention

Le joueur vient de finir Dead Space 2 avec Marker Patch et veut le même confort sur Dead Space 3 : les corrections du portage PC (souris, images par seconde, bugs liés au framerate, stabilité) et des options d'affichage (FOV, ultra-large), réglables **depuis le jeu**, sans éditer de fichier à la main.

Réussite = on lance `deadspace3.exe`, le patch se charge tout seul, une touche ouvre un menu de réglages, et chaque correctif activé marche sans casser la partie ni les mods déjà installés.

## Objectifs

- Reprendre l'essentiel des corrections de Marker Patch (Dead Space 2) applicables à Dead Space 3, qui partage le même moteur Visceral.
- Ajouter : FOV, limiteur d'images, réglage du V-Sync, souris brute.
- Public visé : d'abord le joueur, **publication publique un jour** (Steam et EA App compris). Le code est donc écrit pour être publié dès le départ : signatures plutôt qu'adresses fixes, détection de version, désactivation propre de tout correctif introuvable.
- Matériel du joueur : écran 16:9 à **280 Hz**, **clavier + souris**. Par défaut, la limite d'images suit **la fréquence de l'écran du joueur** (détectée automatiquement, quelle qu'elle soit : 60, 144, 280 Hz…), avec possibilité de la changer dans le menu ; les corrections de framerate doivent donc tenir à n'importe quelle fréquence courante (testées ici à 280 Hz) ; la souris est prioritaire ; le menu se pilote à la souris (navigation manette non requise).
- Un menu en surimpression (touche, par défaut F1) pour régler chaque option à chaud quand c'est possible, sauvegardé dans `TauPatch.ini`.
- Plus tard (dernière phase) : une entrée « TauPatch » dans le menu Extras du jeu, comme Marker Patch.

## Non-objectifs

- Rien qui touche à la protection anti-copie, à l'activation, au compte EA ou au multijoueur/coop en ligne.
- Pas de nouveau contenu (armes, costumes, DLC) dans les premières phases.
- Pas d'ultra-large (21:9 / 32:9) : le joueur ne peut pas le tester ; à reconsidérer seulement si des testeurs ultra-large se présentent avant la publication.
- Pas de remplacement de textures : c'est le rôle du chargeur déjà présent (`d3d9.dll` + `dsmods`).

## Anti-objectifs (échec même si « ça marche »)

- Corrompre ou rendre incompatibles les sauvegardes.
- Casser le chargeur de textures existant (`d3d9.dll`, `dsmod.json`, packs 2K).
- Planter le jeu quand un correctif ne trouve pas son code : un correctif introuvable se désactive et l'écrit dans le journal, il ne plante jamais.
- Modifier un fichier du jeu sur le disque sans que le joueur l'ait demandé. Tout se fait en mémoire ; désinstaller = supprimer les fichiers du patch. Seule exception : l'option « patch 4 Go » (phase 5), lancée à la main par le joueur, qui fait d'abord une copie de sauvegarde de l'exe.

## Contraintes constatées

- `deadspace3.exe` : PE 32 bits x86, Direct3D 9, SHA-256 `b06504c252aa866eb2b8fd40c6ac66de53c96253166cbc54554f580630b21f83`. Le drapeau « 4 Go » (LAA) est déjà posé (une copie `deadspace3.exe.backup` sans ce drapeau existe).
- Imports utiles : `d3d9.dll` (Direct3DCreate9), `DINPUT8.dll` (DirectInput8Create), `XINPUT1_3.dll`, `WINMM` (timeGetTime, timeBeginPeriod), `QueryPerformanceCounter`, `SetThreadAffinityMask`, `GetSystemInfo`.
- `d3d9.dll` dans le dossier du jeu est **déjà pris** par un chargeur de textures (journal `dsmod.log`). Le patch se charge donc via un proxy **`dinput8.dll`** qui renvoie `DirectInput8Create` vers la vraie DLL système.
- Inventaire du dossier du jeu (vérifié) : aucun `dinput8.dll`, `version.dll`, `winmm.dll` ni chargeur ASI. Seules DLL tierces à la racine : `d3d9.dll` (chargeur de textures) et les `GDFBinary_*.dll` d'origine ; `Core\` contient `Activation.dll`/`ActivationUI.exe` et Qt (non touchés) ; `dsmods\` ne contient que trois packs `.tpf`. Le nom `dinput8.dll` est donc libre. Si un jour un autre `dinput8.dll` apparaît, le patch le charge à la place de la DLL système (chaînage).
- Seule cette version de l'exe est testable ici. Le patch trouve le code par signatures d'octets (pas d'adresses fixes) pour viser aussi les versions Steam et EA App ; leur prise en charge sera confirmée par des testeurs avant la publication. La version publiée ne contient ni ne dépend d'aucun fichier de cette copie du jeu.
- Je ne peux pas jouer : le joueur teste en jeu. Chaque phase se termine par une liste de vérifications en jeu et un journal `TauPatch.log` qui dit, pour chaque correctif, s'il est actif ou pourquoi il ne l'est pas.
- Outils disponibles : Visual Studio 2022 (MSVC), CMake. Compilation en Win32 (x86).

## Approches considérées

1. **Menu en surimpression (ImGui) — choisi pour commencer.** Hook de `IDirect3DDevice9::EndScene`/`Present`/`Reset` et de la procédure de fenêtre ; ImGui dessine le menu. Fiable, indépendant du système de menus du jeu, rapide à construire.
2. **Entrée dans le menu Extras du jeu — souhaitée par le joueur, reportée en dernière phase.** Demande de décortiquer le système de menus (UI Scaleform/données du jeu). Plus intégré mais long et fragile. Les réglages et leur sauvegarde seront conçus pour qu'un deuxième « affichage » (le menu Extras) puisse les piloter plus tard sans tout refaire.
3. Fichier `.ini` seul, sans menu : écarté, le joueur veut régler depuis le jeu (le `.ini` reste comme stockage).

Le joueur a choisi : commencer par l'approche 1, viser l'approche 2 ensuite.

## Conception

### Chargement
- `dinput8.dll` (le patch) : à l'attache, charge la vraie `dinput8.dll` depuis le dossier système, exporte `DirectInput8Create` (et les autres exports standard) en les relayant.
- Initialisation : lit `TauPatch.ini` (créé avec les valeurs par défaut s'il manque), ouvre `TauPatch.log`, vérifie l'exe (nom + hash, avertissement seulement si différent), applique les correctifs.
- Charge aussi les `.asi` d'un dossier `plugins\` (comme Marker Patch), pour que d'autres mods puissent cohabiter.

### Correctifs
- Chaque correctif = un module avec : nom, signatures, état (actif / introuvable / désactivé), application, et si possible retrait à chaud.
- Bibliothèques (même choix que Marker Patch) : **safetyhook** (hooks), **Dear ImGui** (menu, backend DX9 + Win32), **mINI** (ini). Licence du projet : **GPL-2.0**, pour pouvoir reprendre du code de Marker Patch.
- Les hooks Direct3D passent par la table virtuelle de l'appareil créé, ce qui marche que l'appareil vienne du vrai `d3d9.dll` ou du chargeur de textures.

### Menu
- Touche configurable (F1 par défaut). Ouvert, il capture souris et clavier et met le jeu en pause d'entrée (pas de tir ni de visée).
- Onglets : Affichage, Images/seconde, Souris & manette, Corrections, À propos (version, état de chaque correctif tiré du journal).
- Une option qui ne peut s'appliquer qu'au redémarrage l'indique.

### Phases
1. **Fondations** : proxy `dinput8.dll`, journal, ini, scanner de signatures, menu ImGui vide mais fonctionnel, cohabitation vérifiée avec le chargeur de textures. Premiers correctifs simples : passer les intros, FOV.
2. **Souris et images par seconde** : entrée souris brute (sensibilité indépendante du framerate, apesanteur incluse), suppression de l'accélération/lissage, déblocage du framerate (le jeu force 30 par défaut d'après un fil EA), limiteur d'images, V-Sync sans plafond à 30.
3. **Bugs à haut framerate** : physique (corps, membres, cheveux), cadence de tir automatique, explosions, animations de menus, ascenseurs/scripts — chaque bug réel de DS3 est d'abord constaté en jeu par le joueur, puis corrigé.
4. **Stabilité et confort** : plantage processeurs > 10 cœurs, affinité des threads, saccades, écrans de chargement minimum, masquage des messages d'erreur réseau et de boutique EA (choix du concepteur : on cache seulement ces messages dans le jeu ; on ne bloque aucun appel réseau et on ne touche jamais à `Core\Activation.dll` ni à rien qui concerne l'activation), blocage des périphériques DirectInput autres que clavier/souris, boutons souris 4-8, filtrage anisotrope forcé, taille des sous-titres, désactivation des tremblements de caméra.
5. **Extras** (au choix ensuite) : entrée dans le menu Extras du jeu ; bouton « patch 4 Go » comme Marker Patch (pose le drapeau LAA dans l'en-tête de l'exe après sauvegarde, détecte si c'est déjà fait — l'exe du joueur l'est déjà, donc l'option affichera « déjà appliqué ») ; meilleur anti-crénelage (FXAA/SMAA), gyroscope manettes PlayStation/Switch.

Chaque phase est livrée, testée en jeu par le joueur, puis on passe à la suivante. L'ordre des phases 3 et 4 peut changer selon ce qui gêne le plus en jeu.

## Laissé au constructeur

- Structure exacte du code, noms de fichiers, format précis des signatures.
- Comment chaque correctif est trouvé dans l'exe (rétro-ingénierie au cas par cas, en s'appuyant sur le code de Marker Patch quand le moteur est le même).
- Valeurs par défaut de l'ini, tant qu'un correctif sans risque est actif par défaut et un correctif qui change le gameplay est désactivé par défaut.
