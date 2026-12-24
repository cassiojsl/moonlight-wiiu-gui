#pragma once

typedef enum { LANG_EN, LANG_PT, LANG_COUNT } ui_lang_t;

// identifier, English, Portuguese
#define UI_STRINGS(X) \
  X(STR_COMPUTERS, "Computers", "Computadores") \
  X(STR_SETTINGS, "Settings", "Configurações") \
  X(STR_SEARCH, "Search the network", "Buscar na rede") \
  X(STR_SEARCH_HELP, "Finds PCs with Sunshine", "Encontra os PCs com o Sunshine aberto") \
  X(STR_SEARCHING, "Searching for computers… %d%%", "Procurando computadores… %d%%") \
  X(STR_SEARCH_FOUND, "Choose your PC.", "Escolha o seu PC.") \
  X(STR_SEARCH_NOTHING, "No PC found. Check that Sunshine is open and that the PC is on the same network.", \
    "Nenhum PC encontrado. Veja se o Sunshine está aberto e se o PC está na mesma rede.") \
  X(STR_SEARCH_NO_NETWORK, "The Wii U isn't connected to a network. Check the internet settings of the console.", \
    "O Wii U não está conectado à rede. Confira as configurações de internet do console.") \
  X(STR_SEARCH_AGAIN, "Search again", "Buscar de novo") \
  X(STR_IN_LIST, "In the list", "Já está na lista") \
  X(STR_ENTER_ADDRESS, "Enter the IP address", "Digitar o endereço IP") \
  X(STR_ADD_COMPUTER, "Add computer", "Adicionar computador") \
  X(STR_ADD_COMPUTER_HELP, "Enter the IP address shown on the PC", "Digite o endereço IP mostrado no PC") \
  X(STR_EDIT_COMPUTER, "Edit %s", "Editar %s") \
  X(STR_REMOVE_COMPUTER, "Remove computer", "Remover computador") \
  X(STR_REMOVE_COMPUTER_HELP, "Takes this PC off the list", "Tira este PC da lista") \
  X(STR_REMOVE_TITLE, "Remove %s?", "Remover %s?") \
  X(STR_REMOVE_BODY, "You can add it again later with its IP address.", "Você pode adicionar de novo depois com o endereço IP.") \
  X(STR_REMOVE, "Remove", "Remover") \
  X(STR_HOST_CHECKING, "Checking", "Verificando") \
  X(STR_HOST_READY, "Ready", "Pronto") \
  X(STR_HOST_UNPAIRED, "Needs pairing", "Precisa parear") \
  X(STR_HOST_OFFLINE, "Off or not on this network", "Desligado ou fora da rede") \
  X(STR_HOSTS_FULL, "The list is full. Remove a computer first.", "A lista está cheia. Remova um computador antes.") \
  X(STR_IP_ADDRESS, "IP address", "Endereço IP") \
  X(STR_IP_ADDRESS_OF_PC, "IP address of the PC", "Endereço IP do PC") \
  X(STR_IP_ADDRESS_HELP, "The number shown on the PC", "O número mostrado no PC") \
  X(STR_IP_HELP, "On Windows, open the Command Prompt and type ipconfig. Use the number on the “IPv4 Address” line.", \
    "No Windows, abra o Prompt de Comando e digite ipconfig. Use o número da linha “Endereço IPv4”.") \
  X(STR_IP_INVALID, "This address is not complete. It has four numbers from 0 to 255, like 192.168.0.15.", \
    "Este endereço não está completo. São quatro números de 0 a 255, como 192.168.0.15.") \
  X(STR_PORT, "Port", "Porta") \
  X(STR_PORT_HELP, "Only change this if you changed the port in Sunshine", "Mude só se você trocou a porta no Sunshine") \
  X(STR_PORT_DEFAULT, "%d (default)", "%d (padrão)") \
  X(STR_PORT_INVALID, "Use a number from 6 to 65535.", "Use um número de 6 a 65535.") \
  X(STR_CONNECT, "Connect", "Conectar") \
  X(STR_SAVE, "Save", "Salvar") \
  X(STR_CONNECTING, "Connecting to %s", "Conectando a %s") \
  X(STR_CONNECTING_BODY, "Looking for the PC on the network", "Procurando o PC na rede") \
  X(STR_CONNECT_FAILED, "Can't connect to %s. Check that the PC is on, Sunshine is running and both are on the same network.", \
    "Não foi possível conectar a %s. Confira se o PC está ligado, com o Sunshine aberto e na mesma rede.") \
  X(STR_KEYS_BROKEN, "The keys on the SD card can't be used. Reset the pairing in the connection settings.", \
    "Não foi possível usar as chaves do cartão SD. Refaça o pareamento nas configurações de conexão.") \
  X(STR_PAIR_TITLE, "Enter this PIN on the PC", "Digite este PIN no PC") \
  X(STR_PAIR_BODY, "In Sunshine, open the configuration page, go to the PIN tab and enter the number. This screen moves on once the PC accepts it.", \
    "No Sunshine, abra a página de configuração, entre na aba PIN e digite o número. A tela avança sozinha quando o PC aceitar.") \
  X(STR_PAIRING_WITH, "Pairing with %s, %s", "Pareando com %s, %s") \
  X(STR_PAIR_BUSY, "Close the game on the PC first", "Feche o jogo no PC primeiro") \
  X(STR_PAIR_BUSY_BODY, "The PC can't be paired while an application is open. Close it on the PC and try again.", \
    "Não dá para parear enquanto um aplicativo está aberto. Feche no PC e tente de novo.") \
  X(STR_PAIR_FAILED, "Pairing didn't work", "O pareamento não funcionou") \
  X(STR_PAIR_FAILED_BODY, "The PC didn't accept the PIN in time. A new number is created when you try again.", \
    "O PC não aceitou o PIN a tempo. Um novo número é criado quando você tentar de novo.") \
  X(STR_OPENING, "Opening %s", "Abrindo %s") \
  X(STR_CLOSING, "Closing %s", "Fechando %s") \
  X(STR_STARTING_VIDEO, "Starting the video from %s", "Iniciando o vídeo de %s") \
  X(STR_PAUSED_TITLE, "The stream is still running", "A transmissão continua aberta") \
  X(STR_PAUSED_BODY, "The game on the PC isn't paused. Press HOME or B to go back to it.", \
    "O jogo no PC não é pausado. Aperte HOME ou B para voltar a ele.") \
  X(STR_RESUME, "Back to the stream", "Voltar para a transmissão") \
  X(STR_END_STREAM, "End the stream", "Encerrar a transmissão") \
  X(STR_ENDING, "Ending the stream…", "Encerrando a transmissão…") \
  X(STR_HOME_HINT, "Press HOME during the stream to open the menu.", "Durante a transmissão, aperte HOME para abrir o menu.") \
  X(STR_NO_APPS, "This PC has no applications", "Este PC não tem aplicativos") \
  X(STR_NO_APPS_BODY, "Add one in Sunshine, on the Applications tab, and connect again.", \
    "Adicione um no Sunshine, na aba Applications, e conecte de novo.") \
  X(STR_LAST_USED_INFO, "Used last time. %s", "Usado da última vez. %s") \
  X(STR_DEFAULT_INFO, "Default application. %s", "Aplicativo padrão. %s") \
  X(STR_RUNNING_INFO, "Open on the PC. %s", "Aberto no PC. %s") \
  X(STR_STREAM_INFO, "%s, %d fps, %s", "%s, %d fps, %s") \
  X(STR_DEFAULT_SET, "%s is now the default application.", "%s agora é o aplicativo padrão.") \
  X(STR_DEFAULT_MISSING, "%s wasn't found on this PC. Choose another application.", \
    "%s não foi encontrado neste PC. Escolha outro aplicativo.") \
  X(STR_OTHER_APP, "Another application", "Outro aplicativo") \
  X(STR_RUNNING_TITLE, "%s is still open on the PC", "%s ainda está aberto no PC") \
  X(STR_RUNNING_BODY, "To open %s, the current application has to be closed. Anything not saved in it will be lost.", \
    "Para abrir %s é preciso fechar o app atual. O que não foi salvo nele será perdido.") \
  X(STR_CONTINUE_APP, "Continue %s", "Continuar %s") \
  X(STR_CLOSE_AND_RETRY, "Close it on the PC and open it again", "Fechar no PC e abrir de novo") \
  X(STR_CLOSE_AND_OPEN, "Close it and open %s", "Fechar e abrir %s") \
  X(STR_QUIT_FAILED, "The PC didn't close %s", "O PC não fechou %s") \
  X(STR_QUIT_FAILED_BODY, "It may have been opened by another device. Close it on the PC and try again.", \
    "Ele pode ter sido aberto por outro aparelho. Feche no PC e tente de novo.") \
  X(STR_ERR_NETWORK, "The network couldn't keep up with the video", "A rede não acompanhou o vídeo") \
  X(STR_ERR_NETWORK_BODY, "The stream used %s and the picture stopped arriving. A lower bitrate usually helps.", \
    "A transmissão usava %s e a imagem parou de chegar. Uma taxa menor costuma resolver.") \
  X(STR_ERR_NO_VIDEO, "No video arrived from the PC", "Nenhum vídeo chegou do PC") \
  X(STR_ERR_NO_VIDEO_BODY, "The firewall on the PC may be blocking it. Allow Sunshine in the firewall and try again.", \
    "O firewall do PC pode estar bloqueando. Libere o Sunshine no firewall e tente de novo.") \
  X(STR_ERR_CAPTURE, "The PC couldn't capture the screen", "O PC não conseguiu capturar a tela") \
  X(STR_ERR_CAPTURE_BODY, "Check that a monitor is on and that no protected video is playing on the PC.", \
    "Confira se há um monitor ligado e se nenhum vídeo protegido está tocando no PC.") \
  X(STR_ERR_LOST, "The connection was lost", "A conexão caiu") \
  X(STR_ERR_LOST_BODY, "If it happens again, choose a lower bitrate in the video settings.", \
    "Se acontecer de novo, escolha uma taxa de bits menor nas configurações de vídeo.") \
  X(STR_ERR_START, "Can't open %s", "Não foi possível abrir %s") \
  X(STR_ERR_START_BODY, "Check on the PC that the application still exists and that Sunshine shows no error.", \
    "Confira no PC se o aplicativo ainda existe e se o Sunshine não mostra um erro.") \
  X(STR_ERROR_CODE, "Error code: %d", "Código do erro: %d") \
  X(STR_RETRY, "Try again", "Tentar de novo") \
  X(STR_RETRY_WITH, "Try again with %s", "Tentar de novo com %s") \
  X(STR_OPEN_VIDEO_SETTINGS, "Open video settings", "Abrir configurações de vídeo") \
  X(STR_BACK_HOME, "Back to start", "Voltar ao início") \
  X(STR_BACK_COMPUTERS, "Back to computers", "Voltar aos computadores") \
  X(STR_SAVE_FAILED, "The settings couldn't be saved to the SD card. They work until you close Moonlight.", \
    "Não foi possível salvar no cartão SD. As mudanças valem até fechar o Moonlight.") \
  X(STR_CANCEL, "Cancel", "Cancelar") \
  X(STR_HINT_START, "Start", "Iniciar") \
  X(STR_HINT_EXIT, "Close", "Fechar") \
  X(STR_HINT_SET_DEFAULT, "Set as default", "Definir como padrão") \
  X(STR_HINT_EDIT, "Edit", "Editar") \
  X(STR_HINT_BACK, "Back", "Voltar") \
  X(STR_HINT_TYPE, "Type", "Digitar") \
  X(STR_HINT_DELETE, "Delete", "Apagar") \
  X(STR_HINT_CHANGE, "Change", "Alterar") \
  X(STR_HINT_SECTION, "Switch section", "Trocar seção") \
  X(STR_HINT_RESET, "Restore defaults", "Restaurar padrão") \
  X(STR_HINT_CHOOSE, "Choose", "Escolher") \
  X(STR_VIDEO, "Video", "Vídeo") \
  X(STR_AUDIO, "Audio", "Áudio") \
  X(STR_CONTROLS, "Controls", "Controles") \
  X(STR_NETWORK, "Connection", "Conexão") \
  X(STR_SESSION, "Session", "Sessão") \
  X(STR_ON, "On", "Ligado") \
  X(STR_OFF, "Off", "Desligado") \
  X(STR_AUTOMATIC, "Automatic", "Automático") \
  X(STR_RESOLUTION, "Resolution", "Resolução") \
  X(STR_RESOLUTION_HELP, "1080p needs more from the network", "1080p exige mais da rede") \
  X(STR_FPS, "Frames per second", "Quadros por segundo") \
  X(STR_FPS_HELP, "60 fps needs a faster network", "60 fps exige uma rede mais rápida") \
  X(STR_BITRATE, "Bitrate", "Taxa de bits") \
  X(STR_BITRATE_HELP, "Lower it if the picture stutters", "Diminua se a imagem travar") \
  X(STR_BITRATE_AUTO, "Automatic (%s)", "Automática (%s)") \
  X(STR_COLOR_RANGE, "Color range", "Faixa de cores") \
  X(STR_COLOR_RANGE_HELP, "Try limited if dark areas lose detail", "Tente a limitada se as sombras perderem detalhes") \
  X(STR_LIMITED, "Limited", "Limitada") \
  X(STR_FULL, "Full", "Completa") \
  X(STR_GAMEPAD_VIDEO, "Video on the GamePad", "Vídeo no GamePad") \
  X(STR_GAMEPAD_VIDEO_HELP, "Turn off to play only on the TV", "Desligue para jogar só pela TV") \
  X(STR_LAN_TIP, "Tip: for a steadier picture, connect the Wii U by cable with a USB LAN adapter (Ethernet) instead of Wi-Fi.", \
    "Dica: para uma imagem mais estável, ligue o Wii U por cabo com o adaptador de rede USB (Ethernet) em vez do Wi-Fi.") \
  X(STR_VIDEO_TIP, "Recommended starting point: 720p, 30 fps and 5 Mbps.", "Ponto de partida recomendado: 720p, 30 fps e 5 Mbps.") \
  X(STR_AUDIO_OUTPUT, "Sound output", "Saída de som") \
  X(STR_AUDIO_OUTPUT_HELP, "Where the sound of the game plays", "Onde o som do jogo toca") \
  X(STR_OUTPUT_BOTH, "TV and GamePad", "TV e GamePad") \
  X(STR_OUTPUT_TV, "TV only", "Só na TV") \
  X(STR_OUTPUT_GAMEPAD, "GamePad only", "Só no GamePad") \
  X(STR_SURROUND, "Sound channels", "Canais de som") \
  X(STR_SURROUND_HELP, "5.1 and 7.1 need a compatible receiver", "5.1 e 7.1 precisam de um aparelho compatível") \
  X(STR_STEREO, "Stereo", "Estéreo") \
  X(STR_LOCALAUDIO, "Sound on the PC", "Som no PC") \
  X(STR_LOCALAUDIO_HELP, "Keeps the sound playing on the PC too", "Mantém o som tocando também no PC") \
  X(STR_GAMEPAD_CONTROL, "GamePad as controller", "GamePad como controle") \
  X(STR_GAMEPAD_CONTROL_HELP, "Turn off to use four Pro Controllers", "Desligue para usar quatro Pro Controllers") \
  X(STR_LAYOUT, "Button layout", "Posição dos botões") \
  X(STR_LAYOUT_HELP, "Same as the Wii U or same as the Xbox", "Igual ao Wii U ou igual ao Xbox") \
  X(STR_TOUCH, "Touch screen", "Tela de toque") \
  X(STR_TOUCH_HELP, "What touch does on the PC", "Como o toque no GamePad age no PC") \
  X(STR_TOUCH_RELATIVE, "Mouse, like a touchpad", "Mouse, como touchpad") \
  X(STR_TOUCH_ABSOLUTE, "Mouse, where you touch", "Mouse, onde você toca") \
  X(STR_TOUCH_SCREEN, "Touch screen", "Tela de toque") \
  X(STR_SENSITIVITY, "Touch sensitivity", "Sensibilidade do toque") \
  X(STR_SENSITIVITY_HELP, "Mouse speed in touchpad mode", "Velocidade do mouse no modo touchpad") \
  X(STR_VIEWONLY, "Watch only", "Só assistir") \
  X(STR_VIEWONLY_HELP, "Sends no input to the PC", "Não envia nenhum comando ao PC") \
  X(STR_REMOTE, "Network type", "Tipo de rede") \
  X(STR_REMOTE_HELP, "Automatic, local network or internet", "Automático, rede local ou internet") \
  X(STR_REMOTE_LOCAL, "Local network", "Rede local") \
  X(STR_REMOTE_INTERNET, "Internet", "Internet") \
  X(STR_PACKET, "Packet size", "Tamanho do pacote") \
  X(STR_PACKET_HELP, "Lower it if you see error 122", "Diminua se aparecer o erro 122") \
  X(STR_REPAIR, "Reset pairing", "Refazer pareamento") \
  X(STR_REPAIR_HELP, "Deletes the keys of this Wii U. Every PC has to be paired again.", \
    "Apaga as chaves deste Wii U. Todos os PCs precisarão ser pareados de novo.") \
  X(STR_REPAIR_TITLE, "Reset pairing?", "Refazer pareamento?") \
  X(STR_REPAIR_CONFIRM, "Delete the keys", "Apagar as chaves") \
  X(STR_REPAIR_BUSY, "Creating new keys. This can take a few seconds.", "Criando novas chaves. Isso pode levar alguns segundos.") \
  X(STR_REPAIR_DONE, "The keys were deleted. Choose a computer to pair again.", "As chaves foram apagadas. Escolha um computador para parear de novo.") \
  X(STR_REPAIR_FAILED, "The keys couldn't be deleted. Check the SD card.", "Não foi possível apagar as chaves. Confira o cartão SD.") \
  X(STR_DEFAULT_APP, "Default application", "Aplicativo padrão") \
  X(STR_DEFAULT_APP_HELP, "Already selected on the start screen", "Já vem selecionado na tela inicial") \
  X(STR_LAST_USED, "Last used", "Último usado") \
  X(STR_APP_LIMIT, "Applications shown", "Aplicativos mostrados") \
  X(STR_APP_LIMIT_HELP, "Default, last used and open ones always appear", "O padrão, o último usado e o aberto sempre aparecem") \
  X(STR_ALL, "All", "Todos") \
  X(STR_AUTO_RETRY, "Try again by itself", "Tentar de novo sozinho") \
  X(STR_AUTO_RETRY_HELP, "Up to 3 times when a stream fails", "Até 3 vezes quando a transmissão falha") \
  X(STR_RETRYING, "Trying again in %d s (%d of %d)", "Tentando de novo em %d s (%d de %d)") \
  X(STR_ANIMATIONS, "Animations", "Animações") \
  X(STR_ANIMATIONS_HELP, "Movement and fading on the start screen", "Movimento e transição das capas na tela inicial") \
  X(STR_AUTOSTREAM, "Start on its own", "Iniciar sozinho") \
  X(STR_AUTOSTREAM_HELP, "Opens the default application when Moonlight starts", "Abre o aplicativo padrão ao abrir o Moonlight") \
  X(STR_CLOSE_OTHER, "If another app is open", "Se outro app estiver aberto") \
  X(STR_CLOSE_OTHER_HELP, "Anything not saved in it will be lost", "O que não foi salvo nele será perdido") \
  X(STR_ASK, "Ask", "Perguntar") \
  X(STR_CLOSE_IT, "Close it", "Fechar sozinho") \
  X(STR_QUIT_AFTER, "Close the app when leaving", "Fechar o app ao sair") \
  X(STR_QUIT_AFTER_HELP, "Closes the app on the PC when the stream ends", "Encerra o app no PC quando a transmissão termina")

typedef enum {
#define X(id, en, pt) id,
  UI_STRINGS(X)
#undef X
  STR_COUNT
} ui_string_id_t;

void ui_set_language(ui_lang_t language);
ui_lang_t ui_get_language(void);
const char *ui_str(ui_string_id_t id);
