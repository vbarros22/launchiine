#include "Lang.h"
#include "utils/logger.h"
#include <coreinit/userconfig.h>
#include <cstring>
#include <unordered_map>

namespace {
    //! columns of the table, in this order
    enum Column { FR,
                  DE,
                  IT,
                  ES,
                  PT,
                  COLUMNS };

    struct Entry {
        const char *english;
        const char *text[COLUMNS];
    };

    // clang-format off
    const Entry TABLE[] = {
        // ZL menu
        {"Folder settings",            {"Réglages du dossier", "Ordnereinstellungen", "Impostazioni cartella", "Ajustes de la carpeta", "Configurações da pasta"}},
        {"System Settings",            {"Paramètres de la console", "Systemeinstellungen", "Impostazioni della console", "Configuración de la consola", "Configurações do Console"}},
        {"Original Wii U Menu",        {"Menu Wii U d'origine", "Originales Wii U-Menü", "Menu Wii U originale", "Menú de Wii U original", "Wii U Menu original"}},
        {"Select this user", {"Sélectionner cet utilisateur", "Diesen Benutzer auswählen", "Seleziona questo utente", "Seleccionar este usuario", "Selecionar este usuário"}},
        {"Nickname",                   {"Surnom", "Spitzname", "Soprannome", "Apodo", "Apelido"}},
        {"Pretendo Network ID",        {"Identifiant Pretendo Network", "Pretendo Network ID", "ID Pretendo Network", "ID de Pretendo Network", "Identificação do Pretendo Network"}},
        {"Online ID",                  {"Identifiant en ligne", "Online-ID", "ID online", "ID en línea", "Identificação online"}},
        {"Nintendo Network ID",        {"Identifiant Nintendo Network", "Nintendo Network ID", "ID Nintendo Network", "ID de Nintendo Network", "Identificação do Nintendo Network"}},
        {"Dark theme",                 {"Thème sombre", "Dunkles Design", "Tema scuro", "Tema oscuro", "Tema escuro"}},
        {"Light theme",                {"Thème clair", "Helles Design", "Tema chiaro", "Tema claro", "Tema claro"}},
        {"Screens",                    {"Écrans", "Bildschirme", "Schermi", "Pantallas", "Telas"}},
        {"Carousel on the TV and the GamePad", {"Carrousel sur la TV et le GamePad", "Karussell auf Fernseher und GamePad", "Carosello su TV e GamePad", "Carrusel en la TV y el GamePad", "Carrossel na TV e no GamePad"}},
        {"Carousel on the TV, grid on the GamePad", {"Carrousel sur la TV, grille sur le GamePad", "Karussell auf dem Fernseher, Raster auf dem GamePad", "Carosello sulla TV, griglia sul GamePad", "Carrusel en la TV, cuadrícula en el GamePad", "Carrossel na TV, grade no GamePad"}},
        {"Grid on the GamePad, game info on the TV", {"Grille sur le GamePad, infos du jeu sur la TV", "Raster auf dem GamePad, Spielinfos auf dem Fernseher", "Griglia sul GamePad, info gioco sulla TV", "Cuadrícula en el GamePad, información del juego en la TV", "Grade no GamePad, informações do jogo na TV"}},
        {"men.rpx not found on the SD card", {"men.rpx introuvable sur la carte SD", "men.rpx nicht auf der SD-Karte gefunden", "men.rpx non trovato sulla scheda SD", "No se encontró men.rpx en la tarjeta SD", "men.rpx não encontrado no cartão SD"}},
        {"Needs %s in the plugins folder (see README)", {"Nécessite %s dans le dossier plugins (voir README)", "Benötigt %s im Ordner plugins (siehe README)", "Serve %s nella cartella plugins (vedi README)", "Necesita %s en la carpeta plugins (ver README)", "Precisa do %s na pasta plugins (veja o README)"}},
        {"Could not write to the SD card", {"Impossible d'écrire sur la carte SD", "Schreiben auf die SD-Karte fehlgeschlagen", "Impossibile scrivere sulla scheda SD", "No se pudo escribir en la tarjeta SD", "Não foi possível gravar no cartão SD"}},
        {"Could not rename men.rpx",   {"Impossible de renommer men.rpx", "men.rpx konnte nicht umbenannt werden", "Impossibile rinominare men.rpx", "No se pudo renombrar men.rpx", "Não foi possível renomear o men.rpx"}},
        // folders
        {"Change color",               {"Changer la couleur", "Farbe ändern", "Cambia colore", "Cambiar color", "Mudar cor"}},
        {"Rename",                     {"Renommer", "Umbenennen", "Rinomina", "Renombrar", "Renomear"}},
        {"Delete folder",              {"Supprimer le dossier", "Ordner löschen", "Elimina cartella", "Eliminar carpeta", "Excluir pasta"}},
        {"Folder settings: %s",        {"Réglages du dossier : %s", "Ordnereinstellungen: %s", "Impostazioni cartella: %s", "Ajustes de la carpeta: %s", "Configurações da pasta: %s"}},
        {"Main grid",                  {"Grille principale", "Hauptraster", "Griglia principale", "Cuadrícula principal", "Grade principal"}},
        {"%s folder",                  {"Dossier %s", "Ordner %s", "Cartella %s", "Carpeta %s", "Pasta %s"}},
        {"New folder...",              {"Nouveau dossier...", "Neuer Ordner...", "Nuova cartella...", "Nueva carpeta...", "Nova pasta..."}},
        {"Move to",                    {"Déplacer vers", "Verschieben nach", "Sposta in", "Mover a", "Mover para"}},
        {"Move \"%s\" to",             {"Déplacer \"%s\" vers", "\"%s\" verschieben nach", "Sposta \"%s\" in", "Mover \"%s\" a", "Mover \"%s\" para"}},
        {"Color of %s",                {"Couleur de %s", "Farbe von %s", "Colore di %s", "Color de %s", "Cor de %s"}},
        {"Delete \"%s\"?",             {"Supprimer \"%s\" ?", "\"%s\" löschen?", "Eliminare \"%s\"?", "¿Eliminar \"%s\"?", "Excluir \"%s\"?"}},
        {"Delete (games go to the main grid)", {"Supprimer (les jeux vont dans la grille principale)", "Löschen (Spiele kommen ins Hauptraster)", "Elimina (i giochi tornano nella griglia principale)", "Eliminar (los juegos van a la cuadrícula principal)", "Excluir (os jogos vão para a grade principal)"}},
        {"Cancel",                     {"Annuler", "Abbrechen", "Annulla", "Cancelar", "Cancelar"}},
        {"Deleted the folder \"%s\"",  {"Dossier \"%s\" supprimé", "Ordner \"%s\" gelöscht", "Cartella \"%s\" eliminata", "Carpeta \"%s\" eliminada", "Pasta \"%s\" excluída"}},
        {"Moved to the main grid",     {"Déplacé dans la grille principale", "Ins Hauptraster verschoben", "Spostato nella griglia principale", "Movido a la cuadrícula principal", "Movido para a grade principal"}},
        {"Moved to \"%s\"",            {"Déplacé dans \"%s\"", "Nach \"%s\" verschoben", "Spostato in \"%s\"", "Movido a \"%s\"", "Movido para \"%s\""}},
        {"Renamed to \"%s\"",          {"Renommé en \"%s\"", "Umbenannt in \"%s\"", "Rinominato in \"%s\"", "Renombrado a \"%s\"", "Renomeado para \"%s\""}},
        {"System",                     {"Système", "System", "Sistema", "Sistema", "Sistema"}},
        {"Blue",                       {"Bleu", "Blau", "Blu", "Azul", "Azul"}},
        {"Light blue",                 {"Bleu clair", "Hellblau", "Azzurro", "Celeste", "Azul-claro"}},
        {"Green",                      {"Vert", "Grün", "Verde", "Verde", "Verde"}},
        {"Yellow",                     {"Jaune", "Gelb", "Giallo", "Amarillo", "Amarelo"}},
        {"Orange",                     {"Orange", "Orange", "Arancione", "Naranja", "Laranja"}},
        {"Red",                        {"Rouge", "Rot", "Rosso", "Rojo", "Vermelho"}},
        {"Pink",                       {"Rose", "Rosa", "Rosa", "Rosa", "Rosa"}},
        {"Purple",                     {"Violet", "Lila", "Viola", "Morado", "Roxo"}},
        {"Brown",                      {"Marron", "Braun", "Marrone", "Marrón", "Marrom"}},
        {"Gray",                       {"Gris", "Grau", "Grigio", "Gris", "Cinza"}},
        // grid
        {"No matches for \"%s\"",      {"Aucun résultat pour \"%s\"", "Keine Treffer für \"%s\"", "Nessun risultato per \"%s\"", "Sin resultados para \"%s\"", "Nada encontrado para \"%s\""}},
        // dialogs
        {"Back",                       {"Retour", "Zurück", "Indietro", "Atrás", "Voltar"}},
        {"Select a display option",    {"Choisissez un mode d'affichage", "Bildschirmmodus wählen", "Scegli una modalità di visualizzazione", "Elige una opción de pantalla", "Escolha uma opção de tela"}},
        {"Use the GamePad as a controller", {"Utiliser le GamePad comme manette", "GamePad als Controller verwenden", "Usa il GamePad come controller", "Usar el GamePad como mando", "Usar o GamePad como controle"}},
        {"TV only",                    {"Téléviseur uniquement", "Nur Fernseher", "Solo TV", "Solo la televisión", "Só na TV"}},
        {"TV and GamePad screen",      {"Téléviseur et écran du GamePad", "Fernseher und GamePad-Bildschirm", "TV e schermo del GamePad", "Televisión y pantalla del GamePad", "TV e tela do GamePad"}},
        {"GamePad screen only",        {"Écran du GamePad uniquement", "Nur GamePad-Bildschirm", "Solo schermo del GamePad", "Solo la pantalla del GamePad", "Só na tela do GamePad"}},
        {"Who will be using the Wii U?", {"Qui va utiliser la Wii U ?", "Wer möchte die Wii U verwenden?", "Chi userà Wii U?", "¿Quién va a usar la Wii U?", "Quem vai usar o Wii U?"}},
        {"A Select    B Cancel",       {"A Choisir    B Annuler", "A Auswählen    B Abbrechen", "A Scegli    B Annulla", "A Elegir    B Cancelar", "A Escolher    B Cancelar"}},
        {"A Select",                   {"A Choisir", "A Auswählen", "A Scegli", "A Elegir", "A Escolher"}},
        {"User %s",                    {"Utilisateur %s", "Benutzer %s", "Utente %s", "Usuario %s", "Usuário %s"}},
        // TV info
        {"Info & covers: GameTDB.com", {"Infos et jaquettes : GameTDB.com", "Infos und Cover: GameTDB.com", "Info e copertine: GameTDB.com", "Información y carátulas: GameTDB.com", "Informações e capas: GameTDB.com"}},
        {"1 player",                   {"1 joueur", "1 Spieler", "1 giocatore", "1 jugador", "1 jogador"}},
        {"1-%s players",               {"1-%s joueurs", "1-%s Spieler", "1-%s giocatori", "1-%s jugadores", "1-%s jogadores"}},
    };
    // clang-format on

    //! cafe.language: 0 JA, 1 EN, 2 FR, 3 DE, 4 IT, 5 ES, 6 ZH, 7 KO, 8 NL, 9 PT, 10 RU, 11 ZH-TW
    int32_t readLanguage() {
        int32_t language = 1;
        int32_t handle   = UCOpen(); // UCHandle is not in the wut of the build image
        if (handle >= 0) {
            alignas(0x40) uint32_t value = 1;
            alignas(0x40) UCSysConfig config;
            memset(&config, 0, sizeof(config));
            strncpy(config.name, "cafe.language", sizeof(config.name) - 1);
            config.dataType = UC_DATATYPE_UNSIGNED_INT;
            config.dataSize = sizeof(value);
            config.data     = &value;
            if (UCReadSysConfig(handle, 1, &config) == 0 && value < 12) {
                language = (int32_t) value;
            }
            UCClose(handle);
        }
        return language;
    }

    int32_t column() {
        static int32_t col = -2;
        if (col == -2) {
            switch (readLanguage()) {
                case 2:
                    col = FR;
                    break;
                case 3:
                    col = DE;
                    break;
                case 4:
                    col = IT;
                    break;
                case 5:
                    col = ES;
                    break;
                case 9:
                    col = PT;
                    break;
                default:
                    col = -1;
                    break; // English, and languages without a translation yet
            }
            DEBUG_FUNCTION_LINE("Menu language column: %d", col);
        }
        return col;
    }
} // namespace

const char *Lang::tr(const char *english) {
    int32_t col = column();
    if (english == nullptr || col < 0) {
        return english;
    }
    static std::unordered_map<std::string, const char *> map;
    if (map.empty()) {
        for (const Entry &e : TABLE) {
            map[e.english] = e.text[col];
        }
    }
    auto it = map.find(english);
    return it != map.end() ? it->second : english;
}

std::string Lang::trf(const char *english, const std::string &arg) {
    std::string text = tr(english);
    size_t pos       = text.find("%s");
    if (pos != std::string::npos) {
        text.replace(pos, 2, arg);
    }
    return text;
}
