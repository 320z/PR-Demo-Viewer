using System;
using System.Globalization;

namespace PRDemoViewer
{
    // A language of the interface. To add one: an entry in All and one more text in every T(...) below.
    sealed class UiLanguage
    {
        public string Code;       // ISO 639-1, as Windows reports it
        public string Name;

        public static readonly UiLanguage[] All =
        {
            new UiLanguage { Code = "en", Name = "English" },
            new UiLanguage { Code = "pt", Name = "Português" },
            new UiLanguage { Code = "es", Name = "Español" },
            new UiLanguage { Code = "ru", Name = "Русский" },
        };
    }

    static class Texts
    {
        static int index;
        public static UiLanguage Current => UiLanguage.All[index];

        // The wanted language, else the one Windows is in, else English.
        public static void Use(string code)
        {
            foreach (string wanted in new[] { code, CultureInfo.CurrentUICulture.TwoLetterISOLanguageName, "en" })
            {
                index = Array.FindIndex(UiLanguage.All, l => l.Code == wanted);
                if (index >= 0) break;
            }
        }

        // One text per language, in the order of UiLanguage.All.
        static string T(params string[] texts) => texts[index];

        public static string CreatedBy => T("Created by samu", "Criado por samu", "Creado por samu", "Автор: samu");
        public static string DiscordCopied(string name) => string.Format(T("Discord name copied: {0}", "Nome no Discord copiado: {0}", "Nombre de Discord copiado: {0}", "Имя в Discord скопировано: {0}"), name);

        public static string Watch => T("Watch", "Assistir", "Ver", "Смотреть");
        public static string Running => T("Demo is open", "Demo aberta", "Demo abierta", "Демо открыто");
        public static string OpenFile => T("Open another file", "Abrir outro arquivo", "Abrir otro archivo", "Открыть другой файл");
        public static string Refresh => T("Refresh list", "Atualizar lista", "Actualizar lista", "Обновить список");
        public static string ChangeFolder => T("Change PR folder", "Trocar pasta do PR", "Cambiar carpeta de PR", "Изменить папку PR");
        public static string LookForUpdates => T("Check for updates on opening", "Procurar atualizações ao abrir", "Buscar actualizaciones al abrir", "Проверять обновления при запуске");
        public static string OpenLogs => T("Open logs folder", "Abrir pasta de registros", "Abrir carpeta de registros", "Открыть папку журналов");
        public static string Settings => T("Settings", "Configurações", "Configuración", "Настройки");
        public static string Language => T("Language", "Idioma", "Idioma", "Язык");
        public static string Uninstall => T("Uninstall", "Desinstalar", "Desinstalar", "Удалить программу");
        public static string Exit => T("Exit", "Sair", "Salir", "Выход");
        public static string ProfileLabel => T("Select a profile", "Selecione um perfil", "Selecciona un perfil", "Выберите профиль");
        public static string ProfileNote => T(
            "The viewer will use this profile's graphics settings.",
            "As configurações gráficas desse perfil serão utilizadas no visualizador.",
            "El visor usará la configuración gráfica de este perfil.",
            "Будут использованы графические настройки этого профиля.");
        public static string DemoFiles => T("Project Reality demos", "Demos do Project Reality", "Demos de Project Reality", "Демо Project Reality");
        public static string ChooseFolder => T(
            "Select the Project Reality folder (the one that contains the mods folder).",
            "Selecione a pasta do Project Reality (a que contém a pasta mods).",
            "Selecciona la carpeta de Project Reality (la que contiene la carpeta mods).",
            "Выберите папку Project Reality (ту, в которой находится папка mods).");
        public static string NotFound => T(
            "Project Reality was not found on this computer. Use Settings > Change PR folder to point to it.",
            "Não encontrei o Project Reality neste computador. Use Configurações > Trocar pasta do PR para indicar onde ele está.",
            "No encontré Project Reality en este equipo. Usa Configuración > Cambiar carpeta de PR para indicar dónde está.",
            "Project Reality не найден на этом компьютере. Укажите его папку: Настройки > Изменить папку PR.");
        public static string WrongFolder => T(
            "That folder does not contain Project Reality. Choose the one that has mods\\pr inside.",
            "Essa pasta não contém o Project Reality. Escolha a pasta que tem mods\\pr dentro.",
            "Esa carpeta no contiene Project Reality. Elige la que tiene mods\\pr dentro.",
            "В этой папке нет Project Reality. Выберите ту, внутри которой есть mods\\pr.");
        // {0} is the demo folder, shown as a link.
        public static string NoDemos => T(
            "No demos in {0}. Turn on demo recording in PR, or drop a .bf2demo file here.",
            "Nenhuma demo em {0}. Ative a gravação de demos no PR ou arraste um arquivo .bf2demo para cá.",
            "No hay demos en {0}. Activa la grabación de demos en PR o arrastra aquí un archivo .bf2demo.",
            "В папке {0} нет демо. Включите запись демо в PR или перетащите сюда файл .bf2demo.");
        public static string BadDemo(string name) => T(
            name + " could not be read as a demo.",
            "Não consegui ler " + name + " como uma demo.",
            "No pude leer " + name + " como una demo.",
            "Не удалось прочитать " + name + " как демо.");
        public static string MapMissing(string map) => T(
            "The map " + map + " is not in your PR installation, so this demo cannot open.",
            "O mapa " + map + " não está na sua instalação do PR, então esta demo não abre.",
            "El mapa " + map + " no está en tu instalación de PR, así que esta demo no se abre.",
            "Карты " + map + " нет в вашей установке PR, поэтому это демо не откроется.");
        public static string OtherVersion(string demo, string installed) => T(
            "Recorded on PR " + demo + "; yours is " + installed + ". It may not play correctly.",
            "Gravada no PR " + demo + "; o seu é " + installed + ". Pode não abrir direito.",
            "Grabada en PR " + demo + "; el tuyo es " + installed + ". Puede que no se abra bien.",
            "Записано в PR " + demo + ", у вас " + installed + ". Возможны ошибки при воспроизведении.");
        public static string GameAlreadyOpen => T(
            "Close the game that is already open (BF2 or Project Reality) and try again.",
            "Feche o jogo que já está aberto (BF2 ou Project Reality) e tente de novo.",
            "Cierra el juego que ya está abierto (BF2 o Project Reality) e inténtalo de nuevo.",
            "Закройте уже запущенную игру (BF2 или Project Reality) и попробуйте снова.");
        public static string EngineMissing => T(
            "The engine folder next to this program is missing. Install the program again, or extract the whole zip again.",
            "Falta a pasta engine ao lado do programa. Instale o programa de novo ou extraia o zip inteiro de novo.",
            "Falta la carpeta engine junto al programa. Instala el programa de nuevo o extrae el zip completo de nuevo.",
            "Рядом с программой нет папки engine. Установите программу заново или снова распакуйте весь zip-архив.");
        public static string LibraryMissing(string name) => T(
            name + " is missing from the PR folder. Check your Project Reality installation.",
            "Falta " + name + " na pasta do PR. Verifique a instalação do Project Reality.",
            "Falta " + name + " en la carpeta de PR. Revisa tu instalación de Project Reality.",
            "В папке PR нет файла " + name + ". Проверьте установку Project Reality.");
        public static string DirectXMissing => T(
            "A DirectX 9 component is missing. Open Microsoft's download page?",
            "Falta um componente do DirectX 9. Abrir a página da Microsoft para baixar?",
            "Falta un componente de DirectX 9. ¿Abrir la página de Microsoft para descargarlo?",
            "Не хватает компонента DirectX 9. Открыть страницу загрузки Microsoft?");
        public static string RuntimeMissing => T(
            "The Visual C++ Redistributable (x86) is missing. Download Microsoft's installer?",
            "Falta o Visual C++ Redistributable (x86). Baixar o instalador da Microsoft?",
            "Falta Visual C++ Redistributable (x86). ¿Descargar el instalador de Microsoft?",
            "Не хватает Visual C++ Redistributable (x86). Скачать установщик Microsoft?");
        public static string Crashed(string log) => T(
            "The game closed with an error. The logs are in " + log,
            "O jogo fechou com erro. Os registros estão em " + log,
            "El juego se cerró con un error. Los registros están en " + log,
            "Игра закрылась с ошибкой. Журналы находятся в " + log);
        // "demo" keeps its form in Russian.
        public static string Ready(int count) => T(
            count + (count == 1 ? " demo" : " demos") + " in {0}",
            count + (count == 1 ? " demo" : " demos") + " em {0}",
            count + (count == 1 ? " demo" : " demos") + " en {0}",
            count + " демо в {0}");

        public static string UpdateFound(string version) => T(
            "Version " + version + " is available.", "A versão " + version + " está disponível.", "La versión " + version + " está disponible.", "Доступна версия " + version + ".");
        public static string Downloading(string version) => T(
            "Downloading version " + version + "...", "Baixando a versão " + version + "...", "Descargando la versión " + version + "...", "Загрузка версии " + version + "...");
        public static string WhatChanged => T("What changed", "O que mudou", "Qué cambió", "Что нового");
        public static string Update => T("Update", "Atualizar", "Actualizar", "Обновить");
        public static string Download => T("Download", "Baixar", "Descargar", "Скачать");
        public static string NotNow => T("Not now", "Agora não", "Ahora no", "Не сейчас");
        public static string UpdateFailed => T(
            "The update could not be installed. Open its page to download it?",
            "Não consegui instalar a atualização. Abrir a página dela para baixar?",
            "No pude instalar la actualización. ¿Abrir su página para descargarla?",
            "Не удалось установить обновление. Открыть его страницу, чтобы скачать вручную?");

        public static string AskUninstall(string program, string data) => T(
            "Remove PR Demo Viewer from this computer?\n\nWhat will be deleted:\n" + program + "\n" + data +
            "\n\nYour demos, your profiles and Project Reality stay as they are.",
            "Remover o PR Demo Viewer deste computador?\n\nO que será apagado:\n" + program + "\n" + data +
            "\n\nSuas demos, seus perfis e o Project Reality ficam como estão.",
            "¿Quitar PR Demo Viewer de este equipo?\n\nLo que se borrará:\n" + program + "\n" + data +
            "\n\nTus demos, tus perfiles y Project Reality quedan como están.",
            "Удалить PR Demo Viewer с этого компьютера?\n\nБудет удалено:\n" + program + "\n" + data +
            "\n\nВаши демо, профили и Project Reality останутся без изменений.");
        public static string CloseDemoFirst => T(
            "Close the demo that is open first.",
            "Feche primeiro a demo que está aberta.",
            "Cierra primero la demo que está abierta.",
            "Сначала закройте открытое демо.");
        public static string Uninstalled => T(
            "PR Demo Viewer was removed.",
            "O PR Demo Viewer foi removido.",
            "PR Demo Viewer se ha quitado.",
            "Программа PR Demo Viewer удалена.");
        public static string LeftBehind(string folders) => T(
            "PR Demo Viewer was removed. These folders hold files that are not its own, or that are in use, and were kept:\n" + folders,
            "O PR Demo Viewer foi removido. Estas pastas têm arquivos que não são dele, ou que estão em uso, e foram mantidas:\n" + folders,
            "PR Demo Viewer se ha quitado. Estas carpetas tienen archivos que no son suyos, o que están en uso, y se conservaron:\n" + folders,
            "Программа PR Demo Viewer удалена. В этих папках есть чужие или занятые файлы, поэтому они сохранены:\n" + folders);

        // ---- the viewer's shortcuts (Keys.cs, KeysWindow.cs) ----
        public static string KeysItem => T("Viewer shortcuts...", "Atalhos do visualizador...", "Atajos del visor...", "Горячие клавиши просмотра...");
        public static string KeysTitle => T("Viewer shortcuts", "Atalhos do visualizador", "Atajos del visor", "Горячие клавиши просмотра");
        public static string KeysSearch => T("Search", "Pesquisar", "Buscar", "Поиск");
        public static string KeysNothing => T("Nothing found.", "Nada encontrado.", "No se encontró nada.", "Ничего не найдено.");
        public static string KeysAction => T("Action", "Ação", "Acción", "Действие");
        public static string KeysFirst => T("Primary", "Principal", "Principal", "Основная");
        public static string KeysSecond => T("Secondary", "Secundário", "Secundario", "Дополнительная");
        public static string KeysPress => T("Press the shortcut... (Esc clears)", "Aperte o atalho... (Esc limpa)",
            "Pulsa el atajo... (Esc borra)", "Нажмите сочетание... (Esc очищает)");
        public static string KeysReset => T("Restore default", "Restaurar padrão", "Restablecer", "Вернуть по умолчанию");
        public static string KeysDefaults => T("Restore all", "Restaurar tudo", "Restablecer todo", "Сбросить всё");
        public static string KeysClose => T("Close", "Fechar", "Cerrar", "Закрыть");
        public static string KeysGroup(int group) =>
            group == 0 ? T("Camera", "Câmera", "Cámara", "Камера")
            : group == 1 ? T("Movement", "Movimento", "Movimiento", "Движение")
            : group == 2 ? T("Playback", "Reprodução", "Reproducción", "Воспроизведение")
            : group == 3 ? T("View", "Visão", "Vista", "Вид") : T("Game", "Jogo", "Juego", "Игра");
        public static string KeysGameNote => T(
            "The game's own keys: a key or a mouse button alone, without Shift, Ctrl or Alt.",
            "Teclas do próprio jogo: uma tecla ou um botão do mouse, sem Shift, Ctrl ou Alt.",
            "Teclas del propio juego: una tecla o un botón del ratón, sin Shift, Ctrl ni Alt.",
            "Клавиши самой игры: одна клавиша или кнопка мыши, без Shift, Ctrl и Alt.");
        public static string KeysGameFromProfile => T(
            "These come from the selected PR profile. To change them here, turn off the option below.",
            "Estas vêm do perfil do PR selecionado. Para mudá-las aqui, desligue a opção abaixo.",
            "Estas vienen del perfil de PR seleccionado. Para cambiarlas aquí, desactiva la opción de abajo.",
            "Они берутся из выбранного профиля PR. Чтобы изменить их здесь, отключите параметр ниже.");
        public static string KeysMouseSensitivity => T("Mouse sensitivity", "Sensibilidade do mouse", "Sensibilidad del ratón",
            "Чувствительность мыши");
        public static string KeysMouseSensitivityRange => T("As in PR's settings: from 0.05 to 3 (PR's default is 1)",
            "Como nas configurações do PR: de 0,05 a 3 (o padrão do PR é 1)",
            "Como en los ajustes de PR: de 0,05 a 3 (el predeterminado de PR es 1)",
            "Как в настройках PR: от 0,05 до 3 (по умолчанию в PR — 1)");
        public static string KeysSpeedStep => T("Speed change per press", "Quanto cada aperto muda a velocidade",
            "Cuánto cambia la velocidad cada pulsación", "Шаг изменения скорости");
        public static string KeysSpeedStepRange => T("From 0.05x to 5x", "De 0,05x a 5x", "De 0,05x a 5x", "От 0,05x до 5x");
        public static string KeysProfileControls => T(
            "Use the mouse sensitivity and the game's own keys of the selected PR profile",
            "Usar a sensibilidade do mouse e as teclas do próprio jogo do perfil do PR selecionado",
            "Usar la sensibilidad del ratón y las teclas del propio juego del perfil de PR seleccionado",
            "Использовать чувствительность мыши и клавиши самой игры из выбранного профиля PR");
        public static string KeysReserved => T(
            "The console key (the one left of 1) cannot be used.",
            "A tecla do console (a que fica à esquerda do 1) não pode ser usada.",
            "La tecla de la consola (la que está a la izquierda del 1) no se puede usar.",
            "Клавишу консоли (слева от 1) назначить нельзя.");
        public static string KeysTwice(string key, string actions) => T(
            key + " is set for more than one action: " + actions + ".",
            key + " está em mais de uma ação: " + actions + ".",
            key + " está en más de una acción: " + actions + ".",
            key + " назначена нескольким действиям: " + actions + ".");
        public static string KeysGameToo(string key, string use) => T(
            key + " also " + use + " (the game's own shortcut).",
            key + " também " + use + " (atalho do próprio jogo).",
            key + " también " + use + " (atajo del propio juego).",
            key + " также " + use + " (горячая клавиша самой игры).");
        public static string GameKeyConsole => T("opens the console", "abre o console", "abre la consola", "открывает консоль");

        public static string KeyNextCamera => T("Next camera", "Trocar câmera", "Cambiar cámara", "Сменить камеру");
        public static string KeyFreeCamera => T("Free camera", "Câmera livre", "Cámara libre", "Свободная камера");
        public static string KeyThirdPerson => T("Third person", "Terceira pessoa", "Tercera persona", "От третьего лица");
        public static string KeyFirstPerson => T("First person", "Primeira pessoa", "Primera persona", "От первого лица");
        public static string KeyNextPlayer => T("Next player (free camera: the player in view)", "Próximo jogador (câmera livre: o jogador em vista)",
            "Siguiente jugador (cámara libre: el jugador a la vista)", "Следующий игрок (свободная камера: игрок в кадре)");
        public static string KeyPreviousPlayer => T("Previous player", "Jogador anterior", "Jugador anterior", "Предыдущий игрок");
        public static string KeyPlayerInView => T("Follow the player in view", "Seguir o jogador em vista", "Seguir al jugador a la vista",
            "Следовать за игроком в кадре");
        public static string KeyCameraLock => T("Camera lock (third person)", "Travar câmera (terceira pessoa)", "Fijar cámara (tercera persona)",
            "Закрепить камеру (от третьего лица)");
        public static string KeyLockPart => T("What the lock follows: next", "Trocar o que a trava acompanha", "Cambiar lo que sigue la cámara fijada",
            "Сменить, за чем следит камера");
        public static string KeyRecenter => T("Recenter the view (third person)", "Centralizar a visão (terceira pessoa)",
            "Centrar la vista (tercera persona)", "Центрировать вид (от третьего лица)");
        public static string KeySmoothing => T("Camera smoothing: next level", "Suavização da câmera: próximo nível",
            "Suavizado de la cámara: siguiente nivel", "Сглаживание камеры: следующий уровень");
        public static string KeyFlight => T("Change of player: next kind", "Troca de jogador: próximo tipo", "Cambio de jugador: siguiente tipo",
            "Смена игрока: следующий вид");
        public static string KeyForward => T("Forward (third person: up)", "Frente (terceira pessoa: sobe)", "Adelante (tercera persona: sube)",
            "Вперёд (от третьего лица: вверх)");
        public static string KeyBack => T("Back (third person: down)", "Trás (terceira pessoa: desce)", "Atrás (tercera persona: baja)",
            "Назад (от третьего лица: вниз)");
        public static string KeyLeft => T("Left", "Esquerda", "Izquierda", "Влево");
        public static string KeyRight => T("Right", "Direita", "Derecha", "Вправо");
        public static string KeyUp => T("Up", "Subir", "Subir", "Вверх");
        public static string KeyDown => T("Down", "Descer", "Bajar", "Вниз");
        public static string KeySlow => T("Slow", "Devagar", "Lento", "Медленно");
        public static string KeyFast => T("Fast (or forward pressed twice)", "Rápido (ou Frente apertada duas vezes)",
            "Rápido (o Adelante pulsada dos veces)", "Быстро (или «Вперёд» дважды)");
        public static string KeyCloser => T("Third person: closer", "Terceira pessoa: aproximar", "Tercera persona: acercar", "От третьего лица: ближе");
        public static string KeyFarther => T("Third person: farther", "Terceira pessoa: afastar", "Tercera persona: alejar", "От третьего лица: дальше");
        public static string KeyPause => T("Pause / play", "Pausar / continuar", "Pausar / continuar", "Пауза / продолжить");
        public static string KeyBack10 => T("Back 10 seconds", "Voltar 10 segundos", "Retroceder 10 segundos", "Назад на 10 секунд");
        public static string KeyForward10 => T("Forward 10 seconds", "Avançar 10 segundos", "Avanzar 10 segundos", "Вперёд на 10 секунд");
        public static string KeyRestart => T("Back to the start", "Voltar ao início", "Volver al inicio", "В начало");
        public static string KeyFaster => T("Faster", "Aumentar velocidade", "Más rápido", "Быстрее");
        public static string KeySlower => T("Slower", "Reduzir velocidade", "Más lento", "Медленнее");
        public static string KeyFovNarrower => T("Narrower field of view", "Diminuir campo de visão", "Reducir campo de visión", "Сузить поле зрения");
        public static string KeyFovWider => T("Wider field of view", "Aumentar campo de visão", "Ampliar campo de visión", "Расширить поле зрения");
        public static string KeyFovOriginal => T("Original field of view", "Campo de visão original", "Campo de visión original", "Исходное поле зрения");
        public static string KeyLessFog => T("Less fog", "Reduzir neblina", "Menos niebla", "Меньше тумана");
        public static string KeyMoreFog => T("More fog", "Aumentar neblina", "Más niebla", "Больше тумана");
        public static string KeyWalls => T("Players through walls", "Jogadores através das paredes", "Jugadores a través de las paredes", "Игроки сквозь стены");
        public static string KeyNames => T("Players' names", "Nomes dos jogadores", "Nombres de los jugadores", "Имена игроков");
        public static string KeyHealth => T("Health bars", "Barras de vida", "Barras de vida", "Полоски здоровья");
        public static string KeyTagsNearer => T("Names and health bars: nearer only", "Nomes e vida: mais perto",
            "Nombres y vida: más cerca", "Имена и здоровье: ближе");
        public static string KeyTagsFarther => T("Names and health bars: farther too", "Nomes e vida: mais longe",
            "Nombres y vida: más lejos", "Имена и здоровье: дальше");
        public static string KeySightLine => T("Line of sight", "Linha de visão", "Línea de visión", "Линия взгляда");
        public static string KeyRoll => T("Camera tilt", "Inclinação da câmera", "Inclinación de la cámara", "Наклон камеры");
        public static string KeyCinema => T("Cinematic view", "Visão cinemática", "Vista cinemática", "Кинематографический вид");
        public static string KeyBar => T("Bar, demo controls and list of players", "Barra, controles da demo e lista de jogadores",
            "Barra, controles de la demo y lista de jugadores", "Панель, управление демо и список игроков");
        public static string KeyScoreboard => T("Scoreboard (hold)", "Placar (segurar)", "Tabla de puntuación (mantener)",
            "Таблица счёта (удерживать)");
        public static string KeyBigMap => T("Big map", "Mapa grande", "Mapa grande", "Большая карта");
        public static string KeyMapZoom => T("Minimap zoom", "Zoom do minimapa", "Zoom del minimapa", "Масштаб миникарты");

        public static string KeySpace => T("Space", "Espaço", "Espacio", "Пробел");
        public static string KeyArrowUp => T("up arrow", "seta para cima", "flecha arriba", "стрелка вверх");
        public static string KeyArrowDown => T("down arrow", "seta para baixo", "flecha abajo", "стрелка вниз");
        public static string KeyArrowLeft => T("left arrow", "seta para a esquerda", "flecha izquierda", "стрелка влево");
        public static string KeyArrowRight => T("right arrow", "seta para a direita", "flecha derecha", "стрелка вправо");
        public static string KeyLeftShift => T("Left Shift", "Shift esquerdo", "Shift izquierdo", "левый Shift");
        public static string KeyRightShift => T("Right Shift", "Shift direito", "Shift derecho", "правый Shift");
        public static string KeyLeftCtrl => T("Left Ctrl", "Ctrl esquerdo", "Ctrl izquierdo", "левый Ctrl");
        public static string KeyRightCtrl => T("Right Ctrl", "Ctrl direito", "Ctrl derecho", "правый Ctrl");
        public static string KeyLeftAlt => T("Left Alt", "Alt esquerdo", "Alt izquierdo", "левый Alt");
        public static string KeyRightAlt => T("Right Alt", "Alt direito", "Alt derecho", "правый Alt");
        public static string MouseLeft => T("left mouse button", "botão esquerdo do mouse", "botón izquierdo del ratón", "левая кнопка мыши");
        public static string MouseRight => T("right mouse button", "botão direito do mouse", "botón derecho del ratón", "правая кнопка мыши");
        public static string MouseMiddle => T("middle mouse button", "botão do meio do mouse", "botón central del ratón", "средняя кнопка мыши");
        public static string MouseButton => T("mouse button", "botão do mouse", "botón del ratón", "кнопка мыши");
        public static string WheelUp => T("mouse wheel up", "roda do mouse para cima", "rueda del ratón arriba", "колёсико мыши вверх");
        public static string WheelDown => T("mouse wheel down", "roda do mouse para baixo", "rueda del ratón abajo", "колёсико мыши вниз");
    }
}
