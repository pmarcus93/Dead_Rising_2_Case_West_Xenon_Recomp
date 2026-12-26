// The launcher's and the settings panel's strings in the game's subtitle language.
// See ui_strings.h for why and for the font limits that shape the spellings.
//
// Four columns — English, French, Italian, Spanish — in the order of the Xbox
// language IDs 1, 4, 6, 5 (part 99 measured which banks the disc carries).
// Rules the translations follow, because the 5x7 font enforces them:
//   * capitals only, no accents (ECHAP, RESOLUTION, ESPANOL);
//   * the text has to fit where it is drawn, at 12 px a character: 50 for a help line, 54
//     for a line in the launcher's box, and a label with its tag and value on one row.
//     tools/settings_menu_test.cpp lays every string out and fails on one that does not.
// A missing entry is a bug, so the table is indexed by the enum and sized by it:
// a new UiStr without its four strings fails to compile.
#include "ui_strings.h"

#include <cstdio>

#include "settings.h"

namespace
{
struct Entry
{
    const char* en;
    const char* fr;
    const char* it;
    const char* es;
};

constexpr Entry kTable[] = {
    // Resolution
    {"RESOLUTION", "RESOLUTION", "RISOLUZIONE", "RESOLUCION"},
    // DisplayMode
    {"DISPLAY MODE", "MODE AFFICHAGE", "MODO SCHERMO", "MODO PANTALLA"},
    // VSync
    {"VSYNC", "VSYNC", "VSYNC", "VSYNC"},
    // FrameCap
    {"FRAME CAP", "LIMITE FPS", "LIMITE FPS", "LIMITE FPS"},
    // FieldOfView
    {"FIELD OF VIEW", "CHAMP DE VISION", "CAMPO VISIVO", "CAMPO DE VISION"},
    // Shadows
    {"SHADOWS", "OMBRES", "OMBRE", "SOMBRAS"},
    // ShadowBias
    {"SHADOW BIAS", "BIAIS OMBRES", "BIAS OMBRE", "SESGO SOMBRAS"},
    // Msaa
    {"MSAA", "MSAA", "MSAA", "MSAA"},
    // ZombieDetail
    {"ZOMBIE DETAIL", "DETAIL ZOMBIES", "DETTAGLIO ZOMBI", "DETALLE ZOMBIS"},
    // PadLayout
    {"CONTROLLER LAYOUT", "TYPE DE MANETTE", "TIPO DI CONTROLLER", "TIPO DE MANDO"},
    // MouseSensitivity
    {"MOUSE SENSITIVITY", "SENSIBILITE SOURIS", "SENSIBILITA MOUSE", "SENSIBILIDAD RATON"},
    // Subtitles
    {"SUBTITLES", "SOUS-TITRES", "SOTTOTITOLI", "SUBTITULOS"},
    // HelpResolution
    {"RENDER SIZE. LOWER RUNS FASTER",
     "TAILLE DU RENDU. PLUS BAS, PLUS RAPIDE",
     "DIMENSIONE DEL RENDER. PIU BASSA, PIU VELOCE",
     "TAMANO DE RENDER. MENOS ES MAS RAPIDO"},
    // HelpDisplayMode
    {"HOW THE GAME FILLS THE SCREEN",
     "COMMENT LE JEU OCCUPE L'ECRAN",
     "COME IL GIOCO OCCUPA LO SCHERMO",
     "COMO OCUPA EL JUEGO LA PANTALLA"},
    // HelpVSync
    {"STOPS TEARING. CAN ADD A LITTLE INPUT DELAY",
     "EVITE LES DECHIREMENTS. LEGER DELAI POSSIBLE",
     "EVITA IL TEARING. PUO DARE UN LIEVE RITARDO",
     "EVITA EL TEARING. PUEDE DAR ALGO DE RETRASO"},
    // HelpFrameCap
    {"HIGHEST FRAME RATE. OFF IS NO LIMIT",
     "IMAGES PAR SECONDE MAX. NON: SANS LIMITE",
     "FPS MASSIMI. NO: NESSUN LIMITE",
     "FPS MAXIMOS. NO: SIN LIMITE"},
    // HelpFieldOfView
    {"DEGREES WIDER OR NARROWER THAN THE ORIGINAL",
     "DEGRES EN PLUS OU EN MOINS QUE L'ORIGINAL",
     "GRADI IN PIU O IN MENO DELL'ORIGINALE",
     "GRADOS DE MAS O DE MENOS QUE EL ORIGINAL"},
    // HelpShadows
    {"SHADOW SHARPNESS. HIGHER COSTS GPU TIME",
     "NETTETE DES OMBRES. PLUS HAUT CHARGE LE GPU",
     "NITIDEZZA DELLE OMBRE. PIU ALTA, PIU GPU",
     "NITIDEZ DE LAS SOMBRAS. MAS ALTA, MAS GPU"},
    // HelpShadowBias
    {"LOWER KEEPS THIN SHADOWS. 1.00 IS THE ORIGINAL",
     "PLUS BAS GARDE LES OMBRES FINES. ORIGINAL: 1.00",
     "PIU BASSO TIENE LE OMBRE SOTTILI. ORIGINALE: 1.00",
     "MAS BAJO CONSERVA SOMBRAS FINAS. ORIGINAL: 1.00"},
    // HelpMsaa
    {"SMOOTHS JAGGED EDGES. HIGHER COSTS GPU TIME",
     "LISSE LES BORDS. PLUS HAUT CHARGE LE GPU",
     "AMMORBIDISCE I BORDI. PIU ALTO, PIU GPU",
     "SUAVIZA LOS BORDES. MAS ALTO, MAS GPU"},
    // HelpZombieDetail
    {"ZOMBIE DETAIL AT DISTANCE. 1.0 IS THE ORIGINAL",
     "DETAIL DES ZOMBIES AU LOIN. ORIGINAL: 1.0",
     "DETTAGLIO ZOMBI IN LONTANANZA. ORIGINALE: 1.0",
     "DETALLE DE ZOMBIS LEJANOS. ORIGINAL: 1.0"},
    // HelpPadLayout
    {"BUTTON NAMES SHOWN IN THE GAME. NOTHING MOVES",
     "NOMS DES BOUTONS AFFICHES. RIEN NE BOUGE",
     "NOMI DEI TASTI MOSTRATI. NULLA SI SPOSTA",
     "NOMBRES DE BOTONES EN PANTALLA. NADA SE MUEVE"},
    // HelpMouseSensitivity
    {"CAMERA SPEED WITH THE MOUSE",
     "VITESSE DE LA CAMERA A LA SOURIS",
     "VELOCITA DELLA TELECAMERA COL MOUSE",
     "VELOCIDAD DE LA CAMARA CON EL RATON"},
    // HelpSubtitles
    {"LANGUAGE OF THE GAME TEXT AND THESE MENUS",
     "LANGUE DES TEXTES DU JEU ET DE CES MENUS",
     "LINGUA DEI TESTI DEL GIOCO E DI QUESTI MENU",
     "IDIOMA DEL TEXTO DEL JUEGO Y DE ESTOS MENUS"},
    // HelpTabDisplay
    {"WINDOW, FRAME RATE AND FIELD OF VIEW",
     "FENETRE, FPS ET CHAMP DE VISION",
     "FINESTRA, FPS E CAMPO VISIVO",
     "VENTANA, FPS Y CAMPO DE VISION"},
    // HelpTabGraphics
    {"SHADOWS, MSAA AND ZOMBIE DETAIL",
     "OMBRES, MSAA ET DETAIL DES ZOMBIES",
     "OMBRE, MSAA E DETTAGLIO ZOMBI",
     "SOMBRAS, MSAA Y DETALLE DE ZOMBIS"},
    // HelpTabGame
    {"CONTROLLER, MOUSE AND SUBTITLES",
     "MANETTE, SOURIS ET SOUS-TITRES",
     "CONTROLLER, MOUSE E SOTTOTITOLI",
     "MANDO, RATON Y SUBTITULOS"},
    // DefaultIs
    {"DEFAULT %s", "DEFAUT %s", "PREDEFINITO %s", "PREDETERMINADO %s"},
    // NowRunning
    {"NOW RUNNING %s", "EN COURS: %s", "IN USO: %s", "EN USO: %s"},
    // ScreenIs
    {"SCREEN %s", "ECRAN %s", "SCHERMO %s", "PANTALLA %s"},
    // AppliesNextLaunch
    {"APPLIES NEXT LAUNCH", "AU PROCHAIN LANCEMENT", "AL PROSSIMO AVVIO", "SE APLICA AL REINICIAR"},
    // NoEffectHere
    {"NO EFFECT AT THIS RESOLUTION",
     "SANS EFFET A CETTE RESOLUTION",
     "INATTIVO A QUESTA RISOLUZIONE",
     "SIN EFECTO A ESTA RESOLUCION"},
    // LockedBy
    {"LOCKED BY %s", "FIXE PAR %s", "BLOCCATO DA %s", "FIJADO POR %s"},
    // PressToApply
    {"PRESS %s TO APPLY", "%s POUR APPLIQUER", "%s PER APPLICARE", "%s PARA APLICAR"},
    // PressAgainToQuit
    {"PRESS %s AGAIN TO QUIT", "ENCORE %s POUR QUITTER", "ANCORA %s PER USCIRE",
     "%s OTRA VEZ PARA SALIR"},
    // TagNotApplied
    {"NOT APPLIED", "NON APPLIQUE", "NON APPLICATA", "SIN APLICAR"},
    // TagNextLaunch
    {"NEXT LAUNCH", "AU REDEMARRAGE", "AL RIAVVIO", "AL REINICIAR"},
    // TagLocked
    {"LOCKED", "FIXE", "BLOCCATO", "FIJADO"},
    // Window
    {"WINDOW", "FENETRE", "FINESTRA", "VENTANA"},
    // Borderless
    {"BORDERLESS", "SANS BORDURE", "SENZA BORDI", "SIN BORDES"},
    // Fullscreen
    {"FULLSCREEN", "PLEIN ECRAN", "SCHERMO INTERO", "PANTALLA COMPLETA"},
    // Off
    {"OFF", "NON", "NO", "NO"},
    // On
    {"ON", "OUI", "SI", "SI"},
    // Low
    {"LOW", "FAIBLE", "BASSA", "BAJA"},
    // Medium
    {"MEDIUM", "MOYEN", "MEDIA", "MEDIA"},
    // High
    {"HIGH", "ELEVE", "ALTA", "ALTA"},
    // RtLow
    {"RT LOW", "RT FAIBLE", "RT BASSA", "RT BAJA"},
    // RtMedium
    {"RT MEDIUM", "RT MOYEN", "RT MEDIA", "RT MEDIA"},
    // RtHigh
    {"RT HIGH", "RT ELEVE", "RT ALTA", "RT ALTA"},
    // TabDisplay
    {"DISPLAY", "AFFICHAGE", "SCHERMO", "PANTALLA"},
    // TabGraphics
    {"GRAPHICS", "GRAPHISMES", "GRAFICA", "GRAFICOS"},
    // TabGame
    {"GAME", "JEU", "GIOCO", "JUEGO"},
    // KeyEnter
    {"ENTER", "ENTREE", "INVIO", "INTRO"},
    // KeyEsc
    {"ESC", "ECHAP", "ESC", "ESC"},
    // KeyArrows
    {"ARROWS", "FLECHES", "FRECCE", "FLECHAS"},
    // KeyDpad
    {"D-PAD", "CROIX", "CROCE", "CRUCETA"},
    // DoChange
    {"CHANGE", "CHANGER", "CAMBIA", "CAMBIAR"},
    // DoSection
    {"SECTION", "RUBRIQUE", "SEZIONE", "SECCION"},
    // DoApply
    {"APPLY", "APPLIQUER", "APPLICA", "APLICAR"},
    // DoReset
    {"RESET", "DEFAUT", "RIPRISTINA", "RESTABLECER"},
    // DoClose
    {"CLOSE", "FERMER", "CHIUDI", "CERRAR"},
    // DoQuit
    {"QUIT", "QUITTER", "ESCI", "SALIR"},
    // PcSettings
#if defined(__APPLE__)
    {"MAC SETTINGS", "PARAMETRES MAC", "IMPOSTAZIONI MAC", "AJUSTES MAC"},
#else
    {"PC SETTINGS", "PARAMETRES PC", "IMPOSTAZIONI PC", "AJUSTES PC"},
#endif
    // Play
    {"PLAY", "JOUER", "GIOCA", "JUGAR"},
    // InstalledPressKey
    {"GAME INSTALLED - PRESS %s TO PLAY",
     "JEU INSTALLE - %s POUR JOUER",
     "GIOCO INSTALLATO - %s PER GIOCARE",
     "JUEGO INSTALADO - %s PARA JUGAR"},
    // InstallTheGame
    {"INSTALL THE GAME", "INSTALLER LE JEU", "INSTALLA IL GIOCO", "INSTALAR EL JUEGO"},
    // InstallHow
    {"DROP YOUR XBLA PACKAGE FILE ONTO THIS WINDOW",
     "DEPOSEZ LE PAQUET XBLA SUR CETTE FENETRE",
     "TRASCINA IL PACCHETTO XBLA SU QUESTA FINESTRA",
     "ARRASTRA EL PAQUETE XBLA A ESTA VENTANA"},
    // InstallSize
    {"ABOUT 1.2 GB. NEEDS 3 GB OF FREE SPACE",
     "ENVIRON 1.2 GO. 3 GO D'ESPACE LIBRE REQUIS",
     "CIRCA 1.2 GB. SERVONO 3 GB LIBERI",
     "UNOS 1.2 GB. NECESITA 3 GB LIBRES"},
    // Installing
    {"INSTALLING", "INSTALLATION", "INSTALLAZIONE", "INSTALANDO"},
    // CopyingPackage
    {"COPYING PACKAGE...", "COPIE DU PAQUET...", "COPIA DEL PACCHETTO...",
     "COPIANDO EL PAQUETE..."},
    // Unpacking
    {"UNPACKING - %u OF %u MB", "EXTRACTION - %u SUR %u MO", "ESTRAZIONE - %u DI %u MB",
     "EXTRAYENDO - %u DE %u MB"},
    // NotAPackage
    {"THAT FILE IS NOT AN XBOX 360 PACKAGE",
     "CE FICHIER N'EST PAS UN PAQUET XBOX 360",
     "QUEL FILE NON E UN PACCHETTO XBOX 360",
     "ESE ARCHIVO NO ES UN PAQUETE XBOX 360"},
    // CouldNotCopy
    {"COULD NOT COPY THE PACKAGE",
     "COPIE DU PAQUET IMPOSSIBLE",
     "IMPOSSIBILE COPIARE IL PACCHETTO",
     "NO SE PUDO COPIAR EL PAQUETE"},
    // InstallFailed
    {"INSTALL FAILED", "ECHEC DE L'INSTALLATION", "INSTALLAZIONE FALLITA", "FALLO DE INSTALACION"},
};
static_assert(sizeof(kTable) / sizeof(kTable[0]) == size_t(UiStr::Count),
              "every UiStr needs its four strings, in enum order");
} // namespace

int UiTextLanguage()
{
    switch (Settings_Language())
    {
        case 4: return 4;   // French
        case 6: return 6;   // Italian
        case 5: return 5;   // Spanish
        default: return 1;  // English — and Japanese (2) / Korean (7), which the
                            // bitmap font cannot draw
    }
}

const char* UiText(UiStr id)
{
    const size_t i = size_t(id);
    if (i >= size_t(UiStr::Count))
        return "?";
    const Entry& e = kTable[i];
    switch (UiTextLanguage())
    {
        case 4: return e.fr;
        case 6: return e.it;
        case 5: return e.es;
        default: return e.en;
    }
}
