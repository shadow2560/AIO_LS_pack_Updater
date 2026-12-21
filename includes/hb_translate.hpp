#ifndef _TRANSLATE_HPP_
#define _TRANSLATE_HPP_

#include <map>
#include <string>
#include <cstring>
#include <stddef.h>

struct HomebrewLanguage {
	const char* code;
	const char* name;
};

extern const HomebrewLanguage homebrew_languages[];
extern const size_t homebrew_language_count;

struct translation_map_comparator {
    bool operator()(const char* left, const char* right) const {
        if (left == right) return false;   // mêmes pointeurs (ou tous deux null)
        if (!left) return true;            // nullptr est "plus petit"
        if (!right) return false;
        return strcmp(left, right) < 0;
    }
};

typedef std::map<const char*, std::string, translation_map_comparator> translation_map;

extern translation_map language_vars;

#define INIT_LNG(X) translation_map X = {\
	{"lng_yes", (std::string) "Oui"}, \
	{"lng_no", (std::string) "Non"}, \
	{"lng_unknown_0", (std::string) "inconnu"}, \
	{"lng_unknown_1", (std::string) "inconnue"}, \
	{"lng_files", (std::string) "fichiers"}, \
	{"lng_partition", (std::string) "partition"}, \
	{"lng_usable", (std::string) "utilisable"}, \
	{"lng_not_usable", (std::string) "inutilisable"}, \
	{"lng_success_reboot_in_five_seconds", (std::string) "Finis!\n\nRedémarrage automatique dans 5 secondes"}, \
	{"lng_error_reboot_to_payload", (std::string) "Payload non trouvé."}, \
	{"lng_error_not_enough_space_on_sd", (std::string) "Erreur, pas assez d'espace sur la SD."}, \
	{"lng_error_copy_file", (std::string) "Erreur de copie de fichier."}, \
	{"lng_calculate_sha256_of_downloaded_file", (std::string) "Vérification du sha256 du fichier téléchargé..."}, \
	{"lng_press_b_to_go_back", (std::string) "Appuyer sur (B) pour revenir au menu précédent."}, \
	{"lng_press_any_key_to_continue", (std::string) "Appuyer sur une touche pour continuer."}, \
	{"lng_display_changelog_choice", (std::string) "Afficher le changelog (synchronisera l'heure de la console)"}, \
	{"lng_error_changelog_display_applet", (std::string) "Affichage du changelog impossible car le homebrew  est en mode applet. Pour utiliser cette fonction vous ne devez pas lancer le homebrew via l'album."}, \
	{"lng_error_changelog_display_no_adress", (std::string) "Affichage du changelog impossible car aucune adresse indiquée dans la configuration du homebrew."}, \
	{"lng_error_no_internet_connection_for_function", (std::string) "Aucune connexion a internet, fonction indisponible."}, \
\
	{"lng_title", (std::string) "%s v%s - par %s"}, \
	{"lng_title_beta", (std::string) "%s v%s - par %s - BETA MODE"}, \
	{"lng_ls_menu", (std::string) "Appuyez sur (LS) pour afficher le changelog du pack (synchronisera l'heure de la console)"}, \
	{"lng_rs_menu", (std::string) "Appuyez sur (RS) pour afficher les contrôles du homebrew"}, \
	{"lng_move_menu", (std::string) "Haut / bas sur les sticks ou la croix : déplacer la sélection. Gauche / droite sur la croix ou les sticks : navigation par pages."}, \
	{"lng_help_page_general", (std::string) "Aide générale"}, \
	{"lng_help_page_screenreader", (std::string) "Aide de la revue d'écran"}, \
	{"lng_textwindow_title", (std::string) "Aide"}, \
	{"lng_changelog_title", (std::string) "Journal des modifications"}, \
	{"lng_error_changelog_download", (std::string) "Impossible de télécharger le journal des modifications."}, \
	{"lng_help_switch_screens", (std::string) "Gauche / droite : page précédente / suivante"}, \
	{"lng_textwindow_help_tabs", (std::string) "L / ZL : onglet précédent. R / ZR : onglet suivant."}, \
	{"lng_textwindow_help_scroll", (std::string) "Haut / bas ou sticks : défiler (maintenir pour accélérer). Gauche / droite : page précédente / suivante. A : lire la page. B : fermer."}, \
	{"lng_firmware_selector_help", (std::string) "Haut / bas ou sticks : choisir. Gauche / droite : page précédente / suivante. A : valider. B : firmware du pack."}, \
	{"lng_payload_selector_help", (std::string) "Haut / bas ou sticks : choisir. Gauche / droite : page précédente / suivante. A : lancer le payload. B : annuler."}, \
	{"lng_payload_selector_title", (std::string) "Sélection du payload"}, \
	{"lng_payload_selector_window_title", (std::string) "Choisir un payload"}, \
	{"lng_payload_folder_missing", (std::string) "Le dossier bootloader/payloads est introuvable."}, \
	{"lng_payload_folder_empty", (std::string) "Aucun payload .bin disponible dans bootloader/payloads."}, \
	{"lng_payload_launch_error", (std::string) "Impossible de charger le payload sélectionné. Vérifiez sa taille et son intégrité."}, \
	{"lng_firmware_use_pack", (std::string) "Installer le firmware fourni avec le pack"}, \
	{"lng_firmware_selector_title", (std::string) "Sélection du firmware"}, \
	{"lng_firmware_selector_window_title", (std::string) "Choisir un firmware"}, \
	{"lng_ask_firmware_external_source", (std::string) "Souhaitez-vous télécharger un firmware externe plutôt que d'utiliser celui fourni avec le pack ?"}, \
	{"lng_firmware_recap_external", (std::string) "Firmware externe sélectionné : %s"}, \
	{"lng_firmware_download_extract_error", (std::string) "Impossible de télécharger, vérifier ou extraire le firmware sélectionné. L'installation est annulée."}, \
	{"lng_firmware_catalog_error", (std::string) "Impossible de récupérer ou d'analyser la liste des firmwares externes. L'installation est annulée."}, \
	{"lng_sha256_calculation_progress", (std::string) "Calcul du SHA-256 : %u%%"}, \
	{"lng_firmware_sha256_finished", (std::string) "Vérification du SHA-256 terminée."}, \
	{"lng_firmware_extract_started", (std::string) "Début de l'extraction du firmware."}, \
	{"lng_archive_extraction_progress", (std::string) "Progression de l'extraction : %u%%"}, \
	{"lng_firmware_sha256_file", (std::string) "Vérification SHA-256 du fichier extrait : %s"}, \
	{"lng_firmware_extract_finished", (std::string) "Extraction du firmware terminée."}, \
	{"lng_textwindow_empty", (std::string) "Aucun contenu dans cet onglet."}, \
	{"lng_textwindow_tab_default", (std::string) "Onglet"}, \
	{"lng_textwindow_position", (std::string) "Ligne %llu sur %llu."}, \
	{"lng_textwindow_init_error", (std::string) "Impossible d initialiser la fenêtre de texte."}, \
	{"lng_screenreader_console_menu", (std::string) "Menu principal"}, \
	{"lng_screenreader_console_logs", (std::string) "Journal des opérations"}, \
	{"lng_screenreader_context_main_menu", (std::string) "Menu principal"}, \
	{"lng_screenreader_context_question", (std::string) "Question"}, \
	{"lng_screenreader_context_operation", (std::string) "Déroulement de l'opération"}, \
	{"lng_screenreader_context_pause", (std::string) "Pause"}, \
	{"lng_screenreader_context_hekate_config", (std::string) "Choix de configuration Hekate"}, \
	{"lng_screenreader_context_help", (std::string) "Aide"}, \
	{"lng_screenreader_context_information", (std::string) "Informations de la console"}, \
	{"lng_screenreader_context_daybreak", (std::string) "Installation du firmware"}, \
	{"lng_screenreader_context_download", (std::string) "Téléchargement"}, \
	{"lng_screenreader_context_extraction", (std::string) "Extraction"}, \
	{"lng_screenreader_console_default", (std::string) "Console"}, \
	{"lng_screenreader_nothing_to_repeat", (std::string) "Aucun élément à répéter."}, \
	{"lng_screenreader_virtual_review_disabled", (std::string) "Revue virtuelle désactivée."}, \
	{"lng_screenreader_console_unreadable", (std::string) "La console active ne peut pas être lue."}, \
	{"lng_screenreader_console_empty", (std::string) "La console est vide."}, \
	{"lng_screenreader_empty_line", (std::string) "Vide"}, \
	{"lng_screenreader_console_changed_review_disabled", (std::string) "La console active a changé. Revue virtuelle désactivée."}, \
	{"lng_screenreader_console_empty_review_disabled", (std::string) "La console est vide. Revue virtuelle désactivée."}, \
	{"lng_screenreader_no_other_console", (std::string) "Aucune autre console disponible."}, \
	{"lng_screenreader_console_start", (std::string) "Début de la console."}, \
	{"lng_screenreader_console_end", (std::string) "Fin de la console."}, \
	{"lng_screenreader_console_review_line_lost", (std::string) "La ligne consultée n'est plus disponible. Repositionnement au début du contenu conservé."}, \
	{"lng_screenreader_reset_done", (std::string) "Paramètres vocaux réinitialisés aux valeurs par défaut."}, \
	{"lng_screenreader_reset_confirmation", (std::string) "Pour réinitialiser les paramètres vocaux, appuyez à nouveau sur ZL et B dans la seconde."}, \
	{"lng_screenreader_datetime", (std::string) "Date et heure de la console : %02d/%02d/%04d à %02d heures %02d minutes %02d secondes."}, \
	{"lng_screenreader_datetime_error", (std::string) "Impossible de récupérer la date et l'heure de la console."}, \
	{"lng_screenreader_ip_address", (std::string) "Adresse IP locale de la console : %u.%u.%u.%u."}, \
	{"lng_screenreader_ip_unavailable", (std::string) "Aucune adresse IP locale n'est actuellement attribuée à la console."}, \
	{"lng_screenreader_ip_error", (std::string) "Impossible de récupérer l'adresse IP locale de la console."}, \
	{"lng_screenreader_position_of", (std::string) "sur"}, \
	{"lng_screenreader_position_enabled", (std::string) "Annonce de la position des éléments activée."}, \
	{"lng_screenreader_position_disabled", (std::string) "Annonce de la position des éléments désactivée."}, \
	{"lng_screenreader_navigation_help_enabled", (std::string) "Aide à la navigation activée."}, \
	{"lng_screenreader_navigation_help_disabled", (std::string) "Aide à la navigation désactivée."}, \
	{"lng_screenreader_voice_label", (std::string) "Voix du synthétiseur : %s."}, \
	{"lng_screenreader_voice_original", (std::string) "originale"}, \
	{"lng_screenreader_voice_masculine", (std::string) "masculine %d"}, \
	{"lng_screenreader_voice_feminine", (std::string) "féminine %d"}, \
	{"lng_screenreader_pitch", (std::string) "Hauteur de la voix : %d."}, \
	{"lng_screenreader_pitch_range", (std::string) "Variation de hauteur : %d."}, \
	{"lng_screenreader_word_gap", (std::string) "Espacement entre les mots : %d."}, \
	{"lng_screenreader_intonation_label", (std::string) "Intonation : %s."}, \
	{"lng_screenreader_intonation_natural", (std::string) "naturelle"}, \
	{"lng_screenreader_intonation_reduced", (std::string) "atténuée"}, \
	{"lng_screenreader_intonation_reduced_no_comma_rise", (std::string) "atténuée sans montée à la virgule"}, \
	{"lng_screenreader_intonation_sentence_rise", (std::string) "montée en fin de phrase"}, \
	{"lng_screenreader_punctuation_label", (std::string) "Annonce de la ponctuation : %s."}, \
	{"lng_screenreader_punctuation_none", (std::string) "aucune"}, \
	{"lng_screenreader_punctuation_all", (std::string) "toute"}, \
	{"lng_screenreader_punctuation_some", (std::string) "sélectionnée"}, \
	{"lng_screenreader_disabled", (std::string) "Revue d’écran désactivée."}, \
	{"lng_screenreader_enabled", (std::string) "Revue d’écran activée."}, \
	{"lng_screenreader_rate", (std::string) "Vitesse de parole : %d."}, \
	{"lng_screenreader_language_auto", (std::string) "Langue du synthétiseur : automatique."}, \
	{"lng_screenreader_language_selected", (std::string) "Langue du synthétiseur : %s."}, \
	{"lng_screenreader_download_started", (std::string) "Téléchargement en cours."}, \
	{"lng_screenreader_download_progress", (std::string) "%d pour cent téléchargés."}, \
	{"lng_screenreader_extraction_started", (std::string) "Extraction en cours."}, \
	{"lng_screenreader_extraction_finished", (std::string) "Extraction terminée."}, \
	{"lng_screenreader_extraction_failed", (std::string) "Échec de l'extraction."}, \
	{"lng_screenreader_clean_started", (std::string) "Nettoyage de la carte SD en cours."}, \
	{"lng_screenreader_clean_finished", (std::string) "Nettoyage de la carte SD terminé."}, \
	{"lng_screenreader_dns_started", (std::string) "Configuration de la protection DNS en cours."}, \
	{"lng_screenreader_dns_success", (std::string) "Protection DNS configurée."}, \
	{"lng_screenreader_dns_failed", (std::string) "Échec de la configuration DNS."}, \
	{"lng_screenreader_dns_no_networks", (std::string) "Aucun réseau Wi-Fi enregistré à configurer."}, \
	{"lng_dns_install_wifi_memory_error", (std::string) "Impossible d'allouer la mémoire pour lire les paramètres Wi-Fi."}, \
	{"lng_screenreader_choice_yes_no", (std::string) "A : %s. B : %s."}, \
	{"lng_screenreader_choice_yes_no_changelog", (std::string) "A : %s. B : %s. X : %s."}, \
	{"lng_screenreader_choice_protected_yes_no", (std::string) "L + R + ZL + ZR + A : %s. B : %s."}, \
	{"lng_screenreader_choice_konami_yes_no", (std::string) "Code Konami : %s. X : %s."}, \
	{"lng_screenreader_sync_started", (std::string) "Synchronisation de l'heure en cours."}, \
	{"lng_screenreader_sync_success", (std::string) "Heure de la console synchronisée avec internet."}, \
	{"lng_screenreader_sync_fallback", (std::string) "Synchronisation internet impossible. L'heure locale a été conservée."}, \
	{"lng_screenreader_help_title", (std::string) "Raccourcis de la revue d'écran :"}, \
	{"lng_screenreader_help_zl_minus", (std::string) "ZL + Moins : annoncer la date et l'heure de la console"}, \
	{"lng_screenreader_help_l_minus", (std::string) "L + Moins : annoncer l'adresse IP locale de la console"}, \
	{"lng_screenreader_help_zl_y", (std::string) "ZL + Y : activer ou désactiver le lecteur d'écran"}, \
	{"lng_screenreader_help_zl_x", (std::string) "ZL + X : répéter le dernier élément lu"}, \
	{"lng_screenreader_help_zl_rate", (std::string) "ZL + Haut / Bas : augmenter ou diminuer la vitesse"}, \
	{"lng_screenreader_help_zl_language", (std::string) "ZL + Gauche / Droite : changer la langue du synthétiseur (si traduction personnalisée active)"}, \
	{"lng_screenreader_help_zl_reset", (std::string) "ZL + B deux fois : réinitialiser les paramètres vocaux"}, \
	{"lng_screenreader_help_zr_y", (std::string) "ZR + Y : activer ou désactiver la revue virtuelle"}, \
	{"lng_screenreader_help_zr_b", (std::string) "ZR + B : interrompre immédiatement la lecture en cours"}, \
	{"lng_screenreader_help_zr_pitch", (std::string) "ZR + Haut / Bas : modifier la hauteur de la voix"}, \
	{"lng_screenreader_help_zr_pitch_range", (std::string) "ZR + Gauche / Droite : modifier la variation de hauteur"}, \
	{"lng_screenreader_help_r_word_gap", (std::string) "R + Haut / Bas : modifier l'espacement entre les mots"}, \
	{"lng_screenreader_help_r_intonation", (std::string) "R + Gauche / Droite : modifier l'intonation"}, \
	{"lng_screenreader_help_r_punctuation", (std::string) "R + Y : modifier l'annonce de la ponctuation"}, \
	{"lng_screenreader_help_l_voice_variant", (std::string) "L + Haut / Bas : changer la variante de voix eSpeak-NG"}, \
	{"lng_screenreader_help_l_position", (std::string) "L + X : activer ou désactiver l'annonce de la position"}, \
	{"lng_screenreader_help_l_navigation", (std::string) "L + Y : activer ou désactiver l'aide à la navigation"}, \
	{"lng_screenreader_help_virtual_title", (std::string) "Pendant la revue virtuelle :"}, \
	{"lng_screenreader_help_virtual_read_lines", (std::string) "Haut / Bas ou axe vertical des sticks : lire les lignes"}, \
	{"lng_screenreader_help_virtual_page", (std::string) "L + Haut / Bas : reculer ou avancer d'une page"}, \
	{"lng_screenreader_help_virtual_console", (std::string) "L + Gauche / Droite : aller au début ou à la fin de la console"}, \
	{"lng_screenreader_help_virtual_switch_console", (std::string) "Gauche / Droite ou axe horizontal des sticks : changer de console"}, \
	{"lng_screenreader_help_virtual_repeat_line", (std::string) "X : relire la ligne courante"}, \
	{"lng_screenreader_help_virtual_read_to_end", (std::string) "Y : lire depuis la ligne courante jusqu'à la fin"}, \
	{"lng_a_menu", (std::string) "Appuyez sur (A) pour sélectionner une option"}, \
	{"lng_x_menu", (std::string) "Appuyez sur (X) pour afficher diverses informations"}, \
	{"lng_y_menu", (std::string) "Appuyez sur (Y) pour enregistrer diverses informations dans un fichier"}, \
	{"lng_minus_menu", (std::string) "Appuyez sur (-) pour passer en mode bêta"}, \
	{"lng_minus_menu_beta", (std::string) "Appuyez sur (-) pour passer en mode stable"}, \
	{"lng_minus_menu_switch", (std::string) "Appuyez sur (-) pour passer entre le mode stable et le mode bêta"}, \
	{"lng_l_r_menu", (std::string) "Appuyez sur (L+R) pour redémarrer la console"}, \
	{"lng_zl_zr_menu", (std::string) "Appuyez sur (ZL+ZR) pour redémarrer la console en utilisant le payload de nettoyage de l'app (à ne faire que si vous savez se que vous faite)"}, \
	{"lng_l_zl_menu", (std::string) "Appuyez sur (L+ZL) pour désactiver l'autoboot sur une configuration de Hekate"}, \
	{"lng_r_zr_menu", (std::string) "Appuyez sur (R+ZR) pour activer l'autoboot sur une configuration de Hekate"}, \
	{"lng_l_zr_menu", (std::string) "Appuyez sur (L+ZR) pour désactiver l'auto-configuration du homebrew ou si la configuration ne donne pas accès aux autres fonctions du homebrew appuyer sur (A) au lancement du homebrew lors de la demande"}, \
	{"lng_r_zl_menu", (std::string) "Appuyez sur (R+ZL) pour configurer et activer l'auto-configuration du homebrew"}, \
	{"lng_plus_menu", (std::string) "Appuyez sur (+) pour quitter l'application"}, \
	{"lng_update_app_menu", (std::string) "= Mise à jour de l'application"}, \
	{"lng_update_pack_menu", (std::string) "= Mise à jour du pack"}, \
	{"lng_update_firmware_menu", (std::string) "= Mise à jour du firmware"}, \
	{"lng_payload_menu", (std::string) "= Lancer un payload"}, \
	{"lng_update_hbmenu_menu", (std::string) "= Installation de l'icône du Homebrew Menu (recommandée si vous ne l'avez pas)"}, \
	{"lng_set_90dns_menu", (std::string) "= Application de la protection DNS sur tous les réseaux Wifi déjà configurés"}, \
	{"lng_protect_console_menu", (std::string) "= Application de configurations pour  protéger au mieux la console lancée sous Atmosphere (Atmosphere 0.18.1 minimum requis)"}, \
	{"lng_install_app_fwd_menu", (std::string) "= Installation de l'icône de ce homebrew"}, \
	{"lng_reset_parental_control_menu", (std::string) "= Réinitialisation du contrôle parental"}, \
	{"lng_sync_time_menu", (std::string) "= Synchroniser l'heure de la console avec internet"}, \
	{"lng_reset_menu", (std::string) "= Réinitialisation du système"}, \
\
	{"lng_infos_begin", (std::string) "Informations:"}, \
	{"lng_infos_is_applet", (std::string) "Homebrew en mode applet, utilisation non recommandée."}, \
	{"lng_infos_is_not_applet", (std::string) "Le homebrew peut utiliser toute la RAM, utilisation recommandée."}, \
	{"lng_infos_pack_version", (std::string) "Version actuelle du pack : %s"}, \
	{"lng_infos_last_pack_version", (std::string) "Dernière version du pack : %s"}, \
	{"lng_infos_console_id", (std::string) "ID de la console : %li"}, \
	{"lng_infos_serial_incognito", (std::string) "Numéro de série de la console  indétectable, Incognito est actif."}, \
	{"lng_infos_serial", (std::string) "Numéro de série de la console : %s"}, \
	{"lng_infos_sysnand", (std::string) "Type de système : %s"}, \
	{"lng_infos_emunand", (std::string) "Type de système : %s via %s"}, \
	{"lng_infos_console_model", (std::string) "Modèle de la console : %s"}, \
	{"lng_infos_fusee_gelee_patch", (std::string) "Etat de l'exploit Fusee Gelee : %s"}, \
	{"lng_infos_actual_firmware_version", (std::string) "Version actuelle du firmware : %s"}, \
	{"lng_infos_actual_atmosphere_version", (std::string) "Version actuelle d'Atmosphere : %s"}, \
	{"lng_infos_90dns_status_ok", (std::string) "Protection 90DNS: Active, la console n'a pas accès aux serveurs de Nintendo."}, \
	{"lng_infos_90dns_status_no_conection", (std::string) "Protection 90DNS: Aucune connexion au réseau, impossible de tester."}, \
	{"lng_infos_90dns_status_not_protected", (std::string) "Protection 90DNS: Danger, un ou plusieurs serveurs de Nintendo ne sont pas bloqués, fort risque de bannissement de la console."}, \
	{"lng_infos_90dns_status_error", (std::string) "Protection 90DNS: Erreur,  vérification impossible."}, \
	{"lng_infos_official_charge", (std::string) "Charge active, charge batterie : %d%%, type de chargeur : officiel"}, \
	{"lng_infos_usb_charge", (std::string) "Charge active, charge batterie : %d%%, type de chargeur : USB ou non officiel"}, \
	{"lng_infos_no_charge", (std::string) "Charge inactive, charge batterie : %d%%"}, \
	{"lng_infos_hekate_autoboot_enabled", (std::string) "Autoboot de Hekate : actif"}, \
	{"lng_infos_hekate_autoboot_disabled", (std::string) "Autoboot de Hekate : inactif"}, \
	{"lng_record_infos_log_not_open_error", (std::string) "Le fichier \"switch/AIO_LS_pack_Updater/console_infos.log\" n'a pas pu être enregistré."}, \
	{"lng_record_infos_success", (std::string) "Le fichier contenant les informations de la console ont été enregistrées dans le fichier \"switch/AIO_LS_pack_Updater/console_infos.log\"."}, \
\
	{"lng_hekate_config_choice_menu_title", (std::string) "Choix de la  configuration lancée  par  l'autoboot de Hekate :"}, \
	{"lng_hekate_config_choice_no_configs_found", (std::string) "Aucune configuration trouvée."}, \
	{"lng_no_hekate_autoboot_config_set_error", (std::string) "Paramètre autoboot de Hekate non défini ou fichiers de configurations non existants."}, \
	{"lng_hekate_autoboot_config_canceled", (std::string) "Configuration de l'autoboot de Hekate annulée."}, \
	{"lng_hekate_param_already_set", (std::string) "Paramètre autoboot de Hekate déjà défini ainsi."}, \
	{"lng_hekate_error_config_file_read", (std::string) "Erreur de lecture du fichier de configuration de Hekate."}, \
	{"lng_hekate_error_temp_file_write", (std::string) "Erreur d'écriture du fichier temporaire de configuration de Hekate."}, \
	{"lng_hekate_replace_config_error", (std::string) "Erreur durant le remplacement du fichier de configuration de Hekate."}, \
	{"lng_hekate_autoboot_enabled_success", (std::string) "Autoboot de Hekate actif."}, \
	{"lng_hekate_autoboot_disabled_success", (std::string) "Autoboot de Hekate inactif."}, \
\
	{"lng_configuring_app_autoconfig", (std::string) "Configuration de l'auto-configuration du homebrew."}, \
	{"lng_autoconfig_recap_begin", (std::string) "Récapitulatif des options choisies pour l'auto-configuration du homebrew :"}, \
	{"lng_autoconfig_recap_full_app_control", (std::string) "Accès aux autres fonctions du homebrew actif."}, \
	{"lng_autoconfig_recap_not_full_app_control", (std::string) "Accès aux autres fonctions du homebrew inactif."}, \
	{"lng_autoconfig_recap_beta_launch", (std::string) "Lancement en mode bêta au démarrage du homebrew actif."}, \
	{"lng_autoconfig_recap_not_not_beta_launch", (std::string) "Lancement en mode bêta au démarrage du homebrew inactif."}, \
	{"lng_autoconfig_set_error", (std::string) "Erreur durant la configuration de l'auto-configuration du homebrew."}, \
	{"lng_autoconfig_set_success", (std::string) "La configuration de l'auto-configuration du homebrew est active, le homebrew va se fermer dans cinq secondes."}, \
	{"lng_autoconfig_disabled", (std::string) "L'auto-configuration du homebrew est inactive."}, \
\
	{"lng_hbmenu_install_begin", (std::string) "Installation du forwarder du Homebrew Menu en cours..."}, \
	{"lng_hbmenu_install_uninstall_begin", (std::string) "Ancienne version du forwarder trouvée, désinstallation de celle-ci..."}, \
	{"lng_hbmenu_install_uninstall_error", (std::string) "Erreur durant la désinstallation de l'ancienne version du forwarder, anulation de l'installation."}, \
	{"lng_hbmenu_install_uninstall_success", (std::string) "Désinstallation de l'ancienne version du forwarder effectuée."}, \
	{"lng_hbmenu_install_success", (std::string) "Installation du forwarder du Homebrew Menu effectuée."}, \
	{"lng_hbmenu_install_error", (std::string) "Une erreur s'est produite durant l'installation du forwarder du Homebrew Menu.\nVos sig_patches ne sont peut-être pas à jour, l'espace restant sur votre stockage est peut-être insufisant ou vous avez peut-être de la corruption de données sur votre SD ou votre nand/emunand."}, \
\
	{"lng_app_fwd_install_begin", (std::string) "Installation du forwarder de ce homebrew en cours..."}, \
	{"lng_app_fwd_install_success", (std::string) "Installation du forwarder de ce homebrew effectuée."}, \
	{"lng_app_fwd_install_error", (std::string) "Une erreur s'est produite durant l'installation du forwarder de ce homebrew.\nVos sig_patches ne sont peut-être pas à jour, l'espace restant sur votre stockage est peut-être insufisant ou vous avez peut-être de la corruption de données sur votre SD ou votre nand/emunand."}, \
\
	{"lng_reset_parental_begin", (std::string) "Réinitialisation du contrôle parental en cours..."}, \
	{"lng_reset_parental_app_error", (std::string) "Réinitialisation de l'association avec l'application du contrôle parental echouée. %d"}, \
	{"lng_reset_parental_app_success", (std::string) "Réinitialisation de l'association avec l'application du contrôle parental réussie."}, \
	{"lng_reset_parental_error", (std::string) "Réinitialisation du contrôle parental échouée. %d"}, \
	{"lng_reset_parental_success", (std::string) "Réinitialisation de l'association avec l'application du contrôle parental réussie."}, \
\
	{"lng_battery_error_10", (std::string) "Impossible d'effectuer cette action dans les conditions actuelles, vous devez attendre d'être au-dessus de 10%% de batterie."}, \
	{"lng_battery_error_20", (std::string) "Impossible d'effectuer cette action dans les conditions actuelles, vous devez attendre d'être au-dessus de 20%% de batterie."}, \
	{"lng_battery_error_30", (std::string) "Impossible d'effectuer cette action dans les conditions actuelles, vous devez attendre d'être au-dessus de 30%% de batterie."}, \
\
	{"lng_ask_disable_autoconfig", (std::string) "Appuyez sur le bouton [A] pour désactiver l'auto-configuration du homebrew ou attendez %.0f secondes..."}, \
	{"lng_ask_autoconfig_full_control", (std::string) "Souhaitez-vous activer l'accès aux autres fonctions du homebrew lorsque l'auto-configuration sera active (si non il faudra appuyer sur le bouton [A] au lancement du homebrew lors de la demande pour pouvoir désactiver l'auto-configuration du homebrew)?"}, \
	{"lng_ask_autoconfig_beta_launch", (std::string) "Souhaitez-vous activer  le lancement en mode bêta au démarrage lorsque l'auto-configuration sera active?"}, \
	{"lng_ask_sd_exfat", (std::string) "Attention, cette fonction ne doit pas être utilisée sur une SD en EXFAT, si votre SD est dans ce format veuillez faire une installation du pack manuellement via un PC (regarder sur votre SD, il est possible qu'un dossier de tutoriels contienne les informations appropriées).\n\nLa SD est-elle en EXFAT, si oui l'installation du pack sera annulée?"}, \
	{"lng_ask_update_firmware", (std::string) "Souhaitez-vous mettre à jour le firmware (si oui les fichiers du thème seront aussi nettoyés)?"}, \
	{"lng_ask_update_firmware_only", (std::string) "Souhaitez-vous seulement mettre à jour le firmware (si oui les fichiers du thème seront aussi nettoyés)?"}, \
	{"lng_ask_update_app", (std::string) "Nouvelle version du homebrew trouvée, souhaitez-vous le mettre à jour?"}, \
	{"lng_ask_app_need_update", (std::string) "Nouvelle version du homebrew trouvée, vous devez le mettre à jour avant de pouvoir effectuer cette action.\n\nSouhaitez-vous mettre à jour le homebrew?"}, \
	{"lng_pack_have_update", (std::string) "Nouvelle version du pack trouvée, la version du pack sur la console est la version %s et la dernière version est la version %s."}, \
	{"lng_pack_have_no_update", (std::string) "Aucune nouvelle version du pack trouvée, la version du pack sur la console est la version %s et la dernière version est la version %s."}, \
	{"lng_ask_pack_have_update", (std::string) "Souhaitez-vous mettre à jour le pack?"}, \
	{"lng_ask_clean_theme", (std::string) "Souhaitez-vous nettoyer les fichiers du thème, utile si mise à jour du firmware par la suite?"}, \
	{"lng_ask_agressive_clean", (std::string) "Souhaitez-vous faire un nettoyage agressif, utile si mise à jour du firmware ou si vous venez d'un autre pack?"}, \
	{"lng_ask_clean_modules", (std::string) "Souhaitez-vous faire un nettoyage des modules, utile si mise à jour du firmware ou si vous venez d'un autre pack?"}, \
	{"lng_ask_keep_files", (std::string) "Souhaitez-vous activer la conservation de certains fichiers (non recommandé en général)?"}, \
	{"lng_ask_hekate_autoboot", (std::string) "Souhaitez-vous activer l'autoboot sur une configuration de Hekate (le choix de la configuration lancée sera a faire durant l'installation du pack et sera obligatoire; pour démarrer sous Hekate avec l'autoboot actif il faut maintenir \"vol-\" au lancement de Hekate (avec certaines puces maintenir le bouton juste après le glitch))? Si non l'autoboot de Hekate sera désactivé."}, \
	{"lng_ask_clean_logos", (std::string) "Souhaitez-vous retirer les logos?"}, \
	{"lng_ask_hbmenu_install", (std::string) "Souhaitez-vous installer l'icône du Homebrew Menu permettant de lancer les homebrews en profitant de toute la RAM de la console (vivement recommandé si vous ne l'avez pas)?"}, \
	{"lng_ask_app_fwd_install", (std::string) "Souhaitez-vous installer l'icône du forwarder de ce homebrew?"}, \
	{"lng_ask_validate_choices", (std::string) "Souhaitez-vous vraiment continuer?"}, \
	{"lng_ask_validate_choices_for_parental_reset", (std::string) "Ceci va réinitialiser le contrôle parental.\n\nSouhaitez-vous vraiment continuer?"}, \
	{"lng_ask_validate_choices_for_sync_time", (std::string) "Souhaitez-vous vraiment synchroniser l'heure de la console via internet?"}, \
	{"lng_ask_validate_choices_for_reset", (std::string) "Ceci va réinitialiser le système, toutes les données liées a celui-ci seront supprimées.\n\nSouhaitez-vous vraiment continuer?"}, \
	{"lng_ask_force_error_with_sha256", (std::string) "Souhaitez-vous quand même continuer malgré l'erreur de la vérification du sha256?"}, \
\
	{"lng_install_firmware_end_error", (std::string) "Une erreur s'est produite durant l'installation du firmware."}, \
	{"lng_install_firmware_end_success", (std::string) "Mise à jour du firmware effectuée."}, \
	{"lng_install_firmware_error_folder_not_found", (std::string) "Le répertoire du firmware pour mettre à jour la console n'a pas pu être ouvert, la mise à jour du firmware ne sera pas faite."}, \
	{"lng_install_firmware_folder_location", (std::string) "Le dossier contenant le firmware est le dossier \"%s\"."}, \
\
	{"lng_db_pause", (std::string) "Appuyez sur \"A\" pour continuer..."}, \
	{"lng_db_atmosphere_not_found_error", (std::string) "Atmosphere non trouvé, Daybreak requière Atmosphere. %d"}, \
	{"lng_db_atmosphere_outdated_error", (std::string) "Version d'Atmosphere dépassée, Daybreak requière Atmosphere 0.14.0 ou supérieure. %d"}, \
	{"lng_db_nso_launch_error", (std::string) "Environement non supporté, Lancez Daybreak via le Homebrew menu. %d"}, \
	{"lng_db_update_not_found_error", (std::string) "Aucune mise à jour trouvée dans le dossier, assurez-vous que vos ncas sont nommés correctement!\nResult: 0x%08x"}, \
	{"lng_db_get_update_infos_error", (std::string) "Echec de la récupération des informations de la mise à jour.\nResult: 0x%08x"}, \
	{"lng_db_update_infos_fw_version", (std::string) "- Version: %d.%d.%d"}, \
	{"lng_db_update_infos_exfat_support", (std::string) "- exFAT: Supporté"}, \
	{"lng_db_update_infos_exfat_no_support", (std::string) "- exFAT: Non supporté"}, \
	{"lng_db_update_infos_fw_version_variations", (std::string) "- Firmware variations: %d"}, \
	{"lng_db_update_validation_error", (std::string) "Echec de la validation de la mise à jour.\nResult: 0x%08x"}, \
	{"lng_db_update_validation_success", (std::string) "La mise à jour est valide!"}, \
	{"lng_db_update_validation_exfat_error", (std::string) "Echec de la validation de l'exFAT.\nResult: 0x%08x"}, \
	{"lng_db_update_validation_missing_content", (std::string) "Contenu manquant:\n- Program id: %016lx\n- Version: %d.%d.%d"}, \
	{"lng_db_update_validation_content_error", (std::string) "Echec de la validation \nResult: 0x%08x"}, \
	{"lng_db_install_process_setup_error", (std::string) "Echec durant la mise en place de la mise à jour.\nResult: 0x%08x"}, \
	{"lng_db_install_process_setup_success", (std::string) "Mise à jour paramétrée."}, \
	{"lng_db_install_process_request_preparation_error", (std::string) "Echec de la requête de préparation de la mise à jour.\nResult: 0x%08x"}, \
	{"lng_db_install_process_preparing", (std::string) "Préparation de la mise à jour..."}, \
	{"lng_db_install_process_get_preparation_result_error", (std::string) "Echec de la récupération du résultat de la préparation de la mise à jour.\nResult: 0x%08x"}, \
	{"lng_db_install_process_preparation_error", (std::string) "Echec de la préparation de la mise à jour.\nResult: 0x%08x"}, \
	{"lng_db_install_process_preparation_result_error", (std::string) "Echec de la vérification pour savoir si la mise à jour a bien été préparée.\nResult: 0x%08x"}, \
	{"lng_db_install_process_preparation_success", (std::string) "Préparation de la mise à jour effectuée."}, \
	{"lng_db_install_process_applying_update", (std::string) "Application de la mise à jour..."}, \
	{"lng_db_install_process_get_progress_error", (std::string) "Echec de la récupération de la progression de la mise à jour.\nResult: 0x%08x"}, \
	{"lng_db_install_process_applying_update_error", (std::string) "Echec de l'application de la mise à jour.\nResult: 0x%08x"}, \
	{"lng_db_install_process_success", (std::string) "Application de la mise à jour effectuée."}, \
	{"lng_db_install_process_reset_to_factory_error", (std::string) "Echec de la réinitialisation d'usine de la console.\nResult: 0x%08x"}, \
	{"lng_db_install_process_reset_to_factory_for_refurbishment_error", (std::string) "Echec de la réinitialisation d'usine pour la redistribution de la console.\nResult: 0x%08x"}, \
	{"lng_db_install_process_reset_to_factory_success", (std::string) "Réinitialisation d'usine effectuée. %d"}, \
	{"lng_db_title", (std::string) "Daybreak-cli %s par shadow256, largement basée sur Daybreak  d'Atmosphere"}, \
	{"lng_db_init_failed_error", (std::string) "Erreur durant le processus d'initialisation."}, \
	{"lng_db_get_hardware_type_error", (std::string) "Echec de la récupération du type de matériel. %d"}, \
	{"lng_db_get_rcm_bug_patch_error", (std::string) "Echec de la récupération du statut du bug RCM. %d"}, \
	{"lng_db_get_emummc_status_error", (std::string) "Echec de la récupération du status de l'emuMMC. %d"}, \
	{"lng_db_patched_model_warning", (std::string) "Attention: Modèle patché détecté, Vous pourriez brûler des Efuses ou rendre la console  inutilisable."}, \
	{"lng_db_update_validation", (std::string) "Validation de la mise à jour, cela peut prendre du temps..."}, \
	{"lng_db_update_validation_failed_error", (std::string) "Echec de la validation de la mise à jour."}, \
	{"lng_db_ask_special_dg", (std::string) "Attention, le firmware actuel est au moins le firmware 21.0.0 et vous tentez d'effectuer un downgrade sous un firmware inférieur, ceci peut poser des soucis si la sauvegarde \"system:/save/8000000000000073\" n'est pas supprimée.\nLa suppression va être tentée après le redémarrage de la console, si cela n'a pas fonctionné vous pouvez tenter via le payload DowngradeFixer par exemple.\nSouhaitez-vous vraiment effectuer le downgrade?"}, \
	{"lng_db_ask_exfat_driver_install", (std::string) "Souhaitez-vous installer le driver EXFAT (recommandé)?"}, \
	{"lng_db_ask_fat32_if_exfat_not_supported", (std::string) "Ce firmware  ne supporte pas l'EXFAT, souhaitez-vous n'utiliser que le FAT32?"}, \
	{"lng_db_update_canceled", (std::string) "Mise à jour annulée."}, \
	{"lng_db_exfat_forced_but_not_supported_error", (std::string) "Erreur: Le firmware EXFAT est manquant ou corrompu."}, \
	{"lng_db_force_unsupported_firmware_enabled", (std::string) "Forçage de la mise à jour sur un firmware non supporté active."}, \
	{"lng_db_ask_force_unsupported_firmware_install", (std::string) "Ce firmware est trop récent et n'est pas encore supporté.\nVoulez-vous l'installer malgré tout?"}, \
	{"lng_db_firmware_not_supported_and_force_install_disabled", (std::string) "Erreur: Ce firmware est trop récent et n'est pas forcé à l'installation, la mise à jour est annulée."}, \
	{"lng_db_reset_to_factory_forced", (std::string) "Réinitialisation d'usine activée"}, \
	{"lng_db_ask_reset_to_factory", (std::string) "Souhaitez-vous réinitialiser la console d'usine?"}, \
	{"lng_db_install_update_begin", (std::string) "Début de la mise en place de la mise à jour..."}, \
\
	{"lng_install_pack_recap_begin", (std::string) "Récapitulatif des options choisies :"}, \
	{"lng_install_pack_recap_firmware_install", (std::string) "Mise à jour du firmware, incluant le nettoyage du thème de la console s'il y en a un."}, \
	{"lng_install_pack_recap_not_install_firmware", (std::string) "Le firmware ne sera pas mis à jour."}, \
	{"lng_install_pack_recap_clean_theme", (std::string) "Nettoyage du thème de la console s'il y en a un."}, \
	{"lng_install_pack_recap_not_clean_theme", (std::string) "Le thème de la console, s'il y en a un, ne sera pas supprimé."}, \
	{"lng_install_pack_recap_agressive_clean", (std::string) "Nettoyage agrressif actif."}, \
	{"lng_install_pack_recap_not_agressive_clean", (std::string) "Nettoyage agressif non actif."}, \
	{"lng_install_pack_recap_clean_modules", (std::string) "Nettoyage des modules actif."}, \
	{"lng_install_pack_recap_not_clean_modules", (std::string) "Nettoyage des modules non actif."}, \
	{"lng_install_pack_recap_keep_files", (std::string) "Conservation de fichiers active."}, \
	{"lng_install_pack_recap_not_keep_files", (std::string) "Conservation de fichiers non active."}, \
	{"lng_install_pack_recap_enable_hekate_autoboot", (std::string) "Autoboot  sur une configuration de Hekate actif."}, \
	{"lng_install_pack_recap_not_enable_hekate_autoboot", (std::string) "Autoboot  sur une configuration de Hekate non  actif."}, \
	{"lng_install_pack_recap_clean_logos", (std::string) "Les logos du pack seront supprimés."}, \
	{"lng_install_pack_recap_not_clean_logos", (std::string) "Les logos du pack ne seront pas supprimés."}, \
	{"lng_install_pack_recap_install_hbmenu", (std::string) "L'icône du Homebrew Menu sera mis en place."}, \
	{"lng_install_pack_recap_not_install_hbmenu", (std::string) "L'icône du Homebrew Menu ne sera pas mis en place."}, \
	{"lng_install_pack_recap_install_app_fwd", (std::string) "L'icône du forwarder de ce homebrew sera mis en place."}, \
	{"lng_install_pack_recap_not_install_app_fwd", (std::string) "L'icône du forwarder de ce homebrew ne sera pas mis en place."}, \
	{"lng_install_pack_download_pack_error", (std::string) "Une erreure est survenue lors du téléchargement du pack."}, \
	{"lng_install_custom_files_pack_download_error", (std::string) "Une erreure est survenue lors du téléchargement du fichier zip complémentaire au pack."}, \
	{"lng_install_pack_file_skip", (std::string) "Saut de la copie du fichier ou dossier \"%s\" via la protection de fichiers"}, \
	{"lng_install_pack_folder_create", (std::string) "Création du répertoir: %s"}, \
	{"lng_install_pack_same_files", (std::string) "Fichier \"%s\" identique dans le zip et sur la SD, copie du fichier non nécessaire."}, \
	{"lng_install_pack_extract_file_protected", (std::string) "Extraction de: %-5s"}, \
	{"lng_install_pack_extract_file", (std::string) "Extraction de: %s"}, \
	{"lng_install_pack_file_write__retrying_error", (std::string) "Erreur d'écriture du fichier \"%s\", tentative d'une nouvelle copie..."}, \
	{"lng_install_pack_file_write_error", (std::string) "Erreur d'écriture du fichier \"%s\", vérifiez l'espace libre sur votre SD."}, \
	{"lng_installing_pack_custom_files", (std::string) "Installation de fichiers complémentaires au pack..."}, \
	{"lng_install_pack_configuring_hekate_autoboot", (std::string) "Configuration de l'autoboot de Hekate..."}, \
\
	{"lng_clean_logos_begin", (std::string) "Suppression des logos..."}, \
	{"lng_clean_theme_begin", (std::string) "Suppression d'un eventuel thème..."}, \
	{"lng_agressive_clean_begin", (std::string) "Nettoyage agressif..."}, \
	{"lng_clean_modules_begin", (std::string) "Nettoyage des modules..."}, \
	{"lng_clean_sd_begin", (std::string) "Nettoyage de la SD:"}, \
	{"lng_clean_sd_clean_unusful_files", (std::string) "Nettoyage des fichiers inutiles..."}, \
	{"lng_clean_sd_finish", (std::string) "Nettoyage de la SD terminé."}, \
\
	{"lng_install_app_download_app_error", (std::string) "Une erreure est survenue lors du téléchargement de l'application."}, \
\
	{"lng_dns_end_install_error", (std::string) "Une erreur s'est produite durant l'application des paramètres DNS."}, \
	{"lng_dns_install_set_init_error", (std::string) "Echec de l'initialisation de set! Err %x"}, \
	{"lng_dns_install_setsys_init_error", (std::string) "Echec de l'initialisation de setsys! Err %x"}, \
	{"lng_dns_install_get_region_code_error", (std::string) "Echec de la récupération de la région! Err %x"}, \
	{"lng_dns_install_display_region_code", (std::string) "Région %s détectée"}, \
	{"lng_dns_install_use_us_dns", (std::string) "Le DNS américain sera utilisé en tant que DNS primaire"}, \
	{"lng_dns_install_use_eu_dns", (std::string) "Le DNS européen sera utilisé en tant que DNS primaire"}, \
	{"lng_dns_install_use_unknown_dns", (std::string) "Région inconnue? Le DNS américain sera utilisé en tant que DNS primaire"}, \
	{"lng_dns_install_aplying", (std::string) "Application de 90dns sur les réseaux wifi..."}, \
	{"lng_dns_install_get_wifi_networks_error", (std::string) "Echec de la récupération des réseaux wifi! Err %x"}, \
	{"lng_dns_install_networs_count", (std::string) "Réseau wifi trouvé: %d"}, \
	{"lng_dns_install_wifi_network_config_error", (std::string) "Echec de la configuration du réseau wifi! Err %x"}, \
	{"lng_dns_install_success", (std::string) "Configuration de 90DNS terminée!\nLa console sera redémarrée pour appliquer les changements"}, \
\
	{"lng_protect_console_begin", (std::string) "Application des configurations de protection..."}, \
	{"lng_protect_console_error", (std::string) "Une erreur s'est produite durant l'application des paramètres pour protéger la console, vérifiez l'espace restant sur votre SD."}, \
\
	{"lng_sync_time_begin", (std::string) "Synchronisation de l'heure..."}, \
	{"lng_sync_time_error", (std::string) "Une erreur s'est produite durant la synchronisation de l'heure avec internet."}, \
	{"lng_sync_time_success", (std::string) "Synchronisation de l'heure effectuée."}, \
\
	{"lng_dl_progress_0", (std::string) "* Téléchargement: %.2fMO à %.2f MO/s *"}, \
	{"lng_dl_progress_1", (std::string) "* Téléchargement: %.2fMO *"}, \
	{"lng_dl_progress_with_bar_0", (std::string) "Téléchargement: %.2fMO sur %.2fMO à %.2f MO/s"}, \
	{"lng_dl_progress_with_bar_1", (std::string) "Téléchargement: %.2fMO sur %.2fMO"}, \
	{"lng_dl_begin", (std::string) "Téléchargement de\n%s\nVeuillez patienter..."}, \
	{"lng_dl_directory_begin", (std::string) "Téléchargement du contenu du dossier %s..."}, \
	{"lng_dl_file_write_error", (std::string) "Ecriture impossible du fichier sur le support de destination."}, \
	{"lng_dl_success", (std::string) "Téléchargement terminé."}, \
	{"lng_dl_dl_error", (std::string) "Le transfert a echoue. Verifiez la connexion Internet et l adresse du fichier puis reessayez."}, \
	{"lng_dl_open_temp_file_error", (std::string) "Creation ou ouverture impossible du fichier de destination pour ecriture."}, \
	{"lng_dl_curl_init_error", (std::string) "Erreur, l'initialisation de curl a echouée, tentez de relancer le téléchargement."}, \
	\
	{"lng_dl_disk_full_error", (std::string) "Espace insuffisant sur le support de destination pour enregistrer le fichier telecharge."}, \
	{"lng_dl_memory_error", (std::string) "Memoire insuffisante pour preparer le telechargement."}, \
	{"lng_dl_http_error", (std::string) "Le serveur a retourne une erreur HTTP. Verifiez l adresse du fichier et reessayez."}, \
	{"lng_dl_empty_error", (std::string) "Le serveur a retourne un fichier vide. Verifiez la ressource distante."}, \
	{"lng_dl_memory_limit_error", (std::string) "Le fichier depasse la taille maximale autorisee pour le telechargement en memoire."}, \
	{"lng_screenreader_nav_menus_help", (std::string) "Appuyer sur haut ou bas pour se déplacer, \"A\" pour valider et \"B\" pour annuler."}, \
	{"lng_screenreader_main_menu_help", (std::string) "Appuyer sur haut ou bas pour se déplacer, gauche ou droite sur la croix ou les sticks pour naviguer par pages, \"A\" pour valider et \"B\" pour annuler. Appuyer sur plus (+) pour quitter le homebrew, sur RS pour afficher l'aide et sur moins (-) pour changer le mode de l'application."}, \
	{"lng_screenreader_normal_switch", (std::string) "Switch de l'application en mode normal."}, \
	{"lng_screenreader_beta_switch", (std::string) "Switch de l'application en mode béta."}, \
	{"lng_screenreader_app_close", (std::string) "Fermeture du homebrew."} \
}

translation_map set_translation_strings();
std::string get_translation_language();
bool is_custom_translation_loaded();

#endif
