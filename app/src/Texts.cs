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

        public const string Site = "https://github.com/samussd";
        public static string CreatedBy => T("Created by samu", "Criado por samu", "Creado por samu");

        public static string Watch => T("Watch", "Assistir", "Ver");
        public static string Running => T("Demo is open", "Demo aberta", "Demo abierta");
        public static string OpenFile => T("Open another file", "Abrir outro arquivo", "Abrir otro archivo");
        public static string Refresh => T("Refresh list", "Atualizar lista", "Actualizar lista");
        public static string ChangeFolder => T("Change PR folder", "Trocar pasta do PR", "Cambiar carpeta de PR");
        public static string LookForUpdates => T("Check for updates on opening", "Procurar atualizações ao abrir", "Buscar actualizaciones al abrir");
        public static string OpenLogs => T("Open logs folder", "Abrir pasta de registros", "Abrir carpeta de registros");
        public static string Settings => T("Settings", "Configurações", "Configuración");
        public static string Language => T("Language", "Idioma", "Idioma");
        public static string Uninstall => T("Uninstall", "Desinstalar", "Desinstalar");
        public static string Exit => T("Exit", "Sair", "Salir");
        public static string ProfileLabel => T("Select a profile", "Selecione um perfil", "Selecciona un perfil");
        public static string ProfileNote => T(
            "The viewer will use this profile's graphics settings.",
            "As configurações gráficas desse perfil serão utilizadas no visualizador.",
            "El visor usará la configuración gráfica de este perfil.");
        public static string DemoFiles => T("Project Reality demos", "Demos do Project Reality", "Demos de Project Reality");
        public static string ChooseFolder => T(
            "Select the Project Reality folder (the one that contains the mods folder).",
            "Selecione a pasta do Project Reality (a que contém a pasta mods).",
            "Selecciona la carpeta de Project Reality (la que contiene la carpeta mods).");
        public static string NotFound => T(
            "Project Reality was not found on this computer. Use Settings > Change PR folder to point to it.",
            "Não encontrei o Project Reality neste computador. Use Configurações > Trocar pasta do PR para indicar onde ele está.",
            "No encontré Project Reality en este equipo. Usa Configuración > Cambiar carpeta de PR para indicar dónde está.");
        public static string WrongFolder => T(
            "That folder does not contain Project Reality. Choose the one that has mods\\pr inside.",
            "Essa pasta não contém o Project Reality. Escolha a pasta que tem mods\\pr dentro.",
            "Esa carpeta no contiene Project Reality. Elige la que tiene mods\\pr dentro.");
        // {0} is the demo folder, shown as a link.
        public static string NoDemos => T(
            "No demos in {0}. Turn on demo recording in PR, or drop a .bf2demo file here.",
            "Nenhuma demo em {0}. Ative a gravação de demos no PR ou arraste um arquivo .bf2demo para cá.",
            "No hay demos en {0}. Activa la grabación de demos en PR o arrastra aquí un archivo .bf2demo.");
        public static string BadDemo(string name) => T(
            name + " could not be read as a demo.",
            "Não consegui ler " + name + " como uma demo.",
            "No pude leer " + name + " como una demo.");
        public static string MapMissing(string map) => T(
            "The map " + map + " is not in your PR installation, so this demo cannot open.",
            "O mapa " + map + " não está na sua instalação do PR, então esta demo não abre.",
            "El mapa " + map + " no está en tu instalación de PR, así que esta demo no se abre.");
        public static string OtherVersion(string demo, string installed) => T(
            "Recorded on PR " + demo + "; yours is " + installed + ". It may not play correctly.",
            "Gravada no PR " + demo + "; o seu é " + installed + ". Pode não abrir direito.",
            "Grabada en PR " + demo + "; el tuyo es " + installed + ". Puede que no se abra bien.");
        public static string GameAlreadyOpen => T(
            "Close the game that is already open (BF2 or Project Reality) and try again.",
            "Feche o jogo que já está aberto (BF2 ou Project Reality) e tente de novo.",
            "Cierra el juego que ya está abierto (BF2 o Project Reality) e inténtalo de nuevo.");
        public static string EngineMissing => T(
            "The engine folder next to this program is missing. Install the program again, or extract the whole zip again.",
            "Falta a pasta engine ao lado do programa. Instale o programa de novo ou extraia o zip inteiro de novo.",
            "Falta la carpeta engine junto al programa. Instala el programa de nuevo o extrae el zip completo de nuevo.");
        public static string LibraryMissing(string name) => T(
            name + " is missing from the PR folder. Check your Project Reality installation.",
            "Falta " + name + " na pasta do PR. Verifique a instalação do Project Reality.",
            "Falta " + name + " en la carpeta de PR. Revisa tu instalación de Project Reality.");
        public static string DirectXMissing => T(
            "A DirectX 9 component is missing. Open Microsoft's download page?",
            "Falta um componente do DirectX 9. Abrir a página da Microsoft para baixar?",
            "Falta un componente de DirectX 9. ¿Abrir la página de Microsoft para descargarlo?");
        public static string RuntimeMissing => T(
            "The Visual C++ Redistributable (x86) is missing. Download Microsoft's installer?",
            "Falta o Visual C++ Redistributable (x86). Baixar o instalador da Microsoft?",
            "Falta Visual C++ Redistributable (x86). ¿Descargar el instalador de Microsoft?");
        public static string Crashed(string log) => T(
            "The game closed with an error. The logs are in " + log,
            "O jogo fechou com erro. Os registros estão em " + log,
            "El juego se cerró con un error. Los registros están en " + log);
        public static string Ready(int count) =>
            count + (count == 1 ? " demo" : " demos") + T(" in {0}", " em {0}", " en {0}");

        public static string UpdateFound(string version) => T(
            "Version " + version + " is available.", "A versão " + version + " está disponível.", "La versión " + version + " está disponible.");
        public static string Downloading(string version) => T(
            "Downloading version " + version + "...", "Baixando a versão " + version + "...", "Descargando la versión " + version + "...");
        public static string WhatChanged => T("What changed", "O que mudou", "Qué cambió");
        public static string Update => T("Update", "Atualizar", "Actualizar");
        public static string Download => T("Download", "Baixar", "Descargar");
        public static string NotNow => T("Not now", "Agora não", "Ahora no");
        public static string UpdateFailed => T(
            "The update could not be installed. Open its page to download it?",
            "Não consegui instalar a atualização. Abrir a página dela para baixar?",
            "No pude instalar la actualización. ¿Abrir su página para descargarla?");

        public static string AskUninstall(string program, string data) => T(
            "Remove PR Demo Viewer from this computer?\n\nWhat will be deleted:\n" + program + "\n" + data +
            "\n\nYour demos, your profiles and Project Reality stay as they are.",
            "Remover o PR Demo Viewer deste computador?\n\nO que será apagado:\n" + program + "\n" + data +
            "\n\nSuas demos, seus perfis e o Project Reality ficam como estão.",
            "¿Quitar PR Demo Viewer de este equipo?\n\nLo que se borrará:\n" + program + "\n" + data +
            "\n\nTus demos, tus perfiles y Project Reality quedan como están.");
        public static string CloseDemoFirst => T(
            "Close the demo that is open first.",
            "Feche primeiro a demo que está aberta.",
            "Cierra primero la demo que está abierta.");
        public static string Uninstalled => T(
            "PR Demo Viewer was removed.",
            "O PR Demo Viewer foi removido.",
            "PR Demo Viewer se ha quitado.");
        public static string LeftBehind(string folders) => T(
            "PR Demo Viewer was removed. These folders hold files that are not its own, or that are in use, and were kept:\n" + folders,
            "O PR Demo Viewer foi removido. Estas pastas têm arquivos que não são dele, ou que estão em uso, e foram mantidas:\n" + folders,
            "PR Demo Viewer se ha quitado. Estas carpetas tienen archivos que no son suyos, o que están en uso, y se conservaron:\n" + folders);
    }
}
