// [CHOSEN, not recovered] OpenBF2's demo viewer: its own texts (see the header). This file is UTF-8 with a
// byte order mark: the compiler reads the letters below by it. A letter new to these texts must also be
// in the bar's font (DemoViewerFont.cpp).
#include "DemoViewerTexts.h"

#include <cstdlib>
#include <cstring>

namespace dice {
namespace hfe {
namespace hud {

namespace {

DemoLanguage chosenLanguage()
{
    const char* const codes[demoLanguageCount] = { "en", "pt", "es", "ru" };
    const char* const wanted = std::getenv("OPENBF2_LANGUAGE");
    for (int i = 0; wanted && i < demoLanguageCount; ++i)
        if (std::strcmp(wanted, codes[i]) == 0)
            return static_cast<DemoLanguage>(i);
    return DemoLanguage_English;
}

DemoLanguage& currentLanguage()
{
    static DemoLanguage language = chosenLanguage();
    return language;
}

} // anonymous namespace

DemoLanguage demoLanguage() { return currentLanguage(); }
void useEnglishDemoTexts() { currentLanguage() = DemoLanguage_English; }

namespace demoTexts {

// ---- on the bar itself: short, there is little room ----

const DemoText distance = { L"Distance", L"Distância", L"Distancia", L"Радиус" };
const DemoText noLimit = { L"All", L"Tudo", L"Todo", L"Все" };
const DemoText team = { L"Team", L"Time", L"Equipo", L"Команда" };
const DemoText scoreboardHelp = {
    L"Click a name to follow that player", L"Clique em um nome para acompanhar o jogador",
    L"Haz clic en un nombre para seguir a ese jugador", L"Щёлкните имя, чтобы следить за игроком" };

const DemoTip lockParts[2][demoBar::lockPartCount] = {
    { { { L"Auto", L"Auto", L"Auto", L"Авто" },
        { L"The seat's turret or, without one, the vehicle.",
          L"A torre do assento ou, se não houver, o veículo.",
          L"La torreta del asiento o, si no hay, el vehículo.",
          L"Башня этого места или, если её нет, сама техника." } },
      { { L"Vehicle", L"Veículo", L"Vehículo", L"Техника" },
        { L"The vehicle's body.", L"O corpo do veículo.", L"El cuerpo del vehículo.", L"Корпус техники." } },
      { { L"Turret", L"Torre", L"Torreta", L"Башня" },
        { L"The turret of the gun.", L"A torre da arma.", L"La torreta del arma.", L"Башня орудия." } },
      { { L"Muzzle", L"Cano", L"Cañón", L"Ствол" },
        { L"The muzzle of the gun.", L"A ponta do cano da arma.", L"La punta del cañón.",
          L"Конец ствола орудия." } } },
    { { { L"Auto", L"Auto", L"Auto", L"Авто" },
        { L"The soldier's aim, from the eyes.", L"A mira do soldado, a partir dos olhos.",
          L"La mira del soldado, desde los ojos.", L"Прицел солдата, от его глаз." } },
      { { L"Head", L"Cabeça", L"Cabeza", L"Голова" },
        { L"The soldier's head.", L"A cabeça do soldado.", L"La cabeza del soldado.", L"Голова солдата." } },
      { { L"Torso", L"Tronco", L"Torso", L"Торс" },
        { L"The soldier's torso.", L"O tronco do soldado.", L"El torso del soldado.", L"Торс солдата." } },
      { { L"Weapon", L"Arma", L"Arma", L"Оружие" },
        { L"The weapon in hand. The view swings with it.", L"A arma na mão. A visão balança com ela.",
          L"El arma en la mano. La vista se mueve con ella.", L"Оружие в руках. Вид качается вместе с ним." } } }
};

// ---- the controls' names, and what they do ----

const DemoTip flights[demoBar::flightCount] = {
    { { L"Cut", L"Corte", L"Corte", L"Сразу" },
      { L"Straight to the other player's view, with no flight.", L"Direto para a visão do outro jogador, sem voo.",
        L"Directo a la vista del otro jugador, sin vuelo.", L"Сразу вид другого игрока, без перелёта." } },
    { { L"Jump", L"Salto", L"Salto", L"Прыжок" },
      { L"An arc over what stands between the two players.", L"Um arco por cima do que está entre os dois jogadores.",
        L"Un arco por encima de lo que hay entre los dos jugadores.", L"Дуга над всем, что между двумя игроками." } },
    { { L"Straight line", L"Linha reta", L"Línea recta", L"По прямой" },
      { L"A straight flight, through buildings.", L"Um voo em linha reta, atravessando construções.",
        L"Un vuelo en línea recta, atravesando edificios.", L"Перелёт по прямой, сквозь здания." } },
    { { L"From above", L"Pelo alto", L"Por arriba", L"Сверху" },
      { L"Up over the map and down to the other player, as in GTA.",
        L"Sobe sobre o mapa e desce no outro jogador, como no GTA.",
        L"Sube sobre el mapa y baja hasta el otro jugador, como en GTA.",
        L"Вверх над картой и вниз к другому игроку, как в GTA." } }
};
const DemoTip back = {
    { L"Back 10 seconds", L"Voltar 10 segundos", L"Retroceder 10 segundos", L"Назад на 10 секунд" },
    { L"Takes the demo 10 seconds back.", L"Volta a demo em 10 segundos.", L"Retrocede la demo 10 segundos.",
      L"Перематывает демо на 10 секунд назад." } };
const DemoTip pause = {
    { L"Pause", L"Pausar", L"Pausar", L"Пауза" },
    { L"Stops the demo. The camera can still move.",
      L"Para a demo. A câmera ainda pode se mover.",
      L"Detiene la demo. La cámara aún se puede mover.",
      L"Останавливает демо. Камеру можно двигать." } };
const DemoTip play = {
    { L"Play", L"Continuar", L"Continuar", L"Продолжить" },
    { L"Plays on at the chosen speed.", L"Continua na velocidade escolhida.",
      L"Continúa a la velocidad elegida.", L"Продолжает с выбранной скоростью." } };
const DemoTip forward = {
    { L"Forward 10 seconds", L"Avançar 10 segundos", L"Avanzar 10 segundos", L"Вперёд на 10 секунд" },
    { L"Takes the demo 10 seconds ahead.", L"Avança a demo em 10 segundos.", L"Adelanta la demo 10 segundos.",
      L"Перематывает демо на 10 секунд вперёд." } };
const DemoTip speed = {
    { L"Speed", L"Velocidade", L"Velocidad", L"Скорость" },
    { L"How fast the demo plays. 1x is the normal speed.", L"Velocidade em que a demo passa. 1x é a normal.",
      L"Velocidad a la que pasa la demo. 1x es la normal.", L"Скорость воспроизведения. Обычная: 1x." } };
const DemoTip smoothing = {
    { L"Camera smoothing", L"Suavização da câmera", L"Suavizado de la cámara", L"Сглаживание камеры" },
    { L"Softens the camera's movement: 1 a little, 3 the most. 0 turns it off.",
      L"Suaviza o movimento da câmera: 1 é pouco, 3 é o máximo. 0 desliga.",
      L"Suaviza el movimiento de la cámara: 1 es poco, 3 es el máximo. 0 lo desactiva.",
      L"Смягчает движение камеры: 1 немного, 3 сильнее всего. 0 выключает." } };
const DemoText smoothingOff = { L"Camera smoothing: off", L"Suavização da câmera: desligada",
    L"Suavizado de la cámara: desactivado", L"Сглаживание камеры: выключено" };
const DemoTip roll = {
    { L"Camera tilt", L"Inclinação da câmera", L"Inclinación de la cámara", L"Наклон камеры" },
    { L"Free camera: {left} and {right} tilt the view. Locked camera: the view tilts with what it follows. Off, the horizon stays level.",
      L"Câmera livre: {left} e {right} inclinam a visão. Câmera travada: a visão inclina com o que ela acompanha. Desligado, o horizonte fica reto.",
      L"Cámara libre: {left} y {right} inclinan la vista. Cámara fijada: la vista se inclina con lo que sigue. Desactivado, el horizonte queda recto.",
      L"Свободная камера: {left} и {right} наклоняют вид. Закреплённая камера: вид наклоняется вместе с целью. Если выключено, горизонт ровный." } };
const DemoTip cinema = {
    { L"Cinematic view", L"Visão cinemática", L"Vista cinemática", L"Кинематографический вид" },
    { L"Hides the game's HUD, maps and messages.", L"Esconde o HUD, os mapas e as mensagens do jogo.",
      L"Oculta el HUD, los mapas y los mensajes del juego.", L"Скрывает интерфейс, карты и сообщения игры." } };
const DemoTip lock = {
    { L"Camera lock", L"Travar câmera", L"Fijar cámara", L"Закрепить камеру" },
    { L"Third person: the view turns with the player or the vehicle.",
      L"Terceira pessoa: a visão gira junto com o jogador ou o veículo.",
      L"Tercera persona: la vista gira con el jugador o el vehículo.",
      L"От третьего лица: вид поворачивается вместе с игроком или техникой." } };
const DemoTip lockPart = {
    { L"What the lock follows", L"O que a trava acompanha", L"Qué sigue la cámara fijada", L"За чем следит камера" },
    { L"The part of the vehicle or of the soldier the locked camera stays on.",
      L"A parte do veículo ou do soldado que a câmera travada acompanha.",
      L"La parte del vehículo o del soldado que sigue la cámara fijada.",
      L"Часть техники или солдата, за которой следит закреплённая камера." } };
const DemoTip flight = {
    { L"Change of player", L"Troca de jogador", L"Cambio de jugador", L"Смена игрока" },
    { L"How the camera goes from one player to the next.", L"Como a câmera vai de um jogador para o outro.",
      L"Cómo va la cámara de un jugador a otro.", L"Как камера переходит от одного игрока к другому." } };
const DemoTip fov = {
    { L"Field of view (FOV)", L"Campo de visão (FOV)", L"Campo de visión (FOV)", L"Поле зрения (FOV)" },
    { L"Lower brings things closer, higher shows more around. The mark is the original value.",
      L"Menor aproxima, maior mostra mais ao redor. A marca é o valor original.",
      L"Menor acerca, mayor muestra más alrededor. La marca es el valor original.",
      L"Меньшее значение приближает, большее расширяет обзор. Метка показывает исходное." } };
const DemoTip fog = {
    { L"Fog", L"Neblina", L"Niebla", L"Туман" },
    { L"How far you can see: 0 is the map's own fog and 3 has none. 2 and 3 may lower the frame rate.",
      L"Até onde dá para ver: 0 é a neblina do mapa e 3 não tem neblina. 2 e 3 podem reduzir o FPS.",
      L"Hasta dónde se ve: 0 es la niebla del mapa y 3 no tiene niebla. 2 y 3 pueden reducir los FPS.",
      L"Дальность обзора: при 0 туман карты, при 3 тумана нет. 2 и 3 могут снизить FPS." } };
const DemoText fogOfMap = { L"The map's own fog", L"Neblina original do mapa", L"Niebla original del mapa",
    L"Туман карты" };
const DemoText fogNone = { L"No fog", L"Sem neblina", L"Sin niebla", L"Без тумана" };
const DemoTip sight = {
    { L"Line of sight", L"Linha de visão", L"Línea de visión", L"Линия взгляда" },
    { L"A line from the followed player to what they look or aim at.",
      L"Uma linha do jogador acompanhado até onde ele olha ou mira.",
      L"Una línea desde el jugador seguido hasta donde mira o apunta.",
      L"Линия от игрока, за которым вы следите, туда, куда он смотрит или целится." } };
const DemoTip walls = {
    { L"Players through walls", L"Jogadores através das paredes", L"Jugadores a través de las paredes",
      L"Игроки сквозь стены" },
    { L"Shows the soldiers behind walls and hills, in their team's colour.",
      L"Mostra os soldados atrás de paredes e morros, na cor do time.",
      L"Muestra a los soldados detrás de paredes y colinas, con el color de su equipo.",
      L"Показывает солдат за стенами и холмами цветом их команды." } };
const DemoTip names = {
    { L"Players' names", L"Nomes dos jogadores", L"Nombres de los jugadores", L"Имена игроков" },
    { L"Names over the players and the vehicles.", L"Nomes sobre os jogadores e os veículos.",
      L"Nombres sobre los jugadores y los vehículos.", L"Имена над игроками и техникой." } };
const DemoTip health = {
    { L"Health bars", L"Barras de vida", L"Barras de vida", L"Полоски здоровья" },
    { L"The health of each soldier and vehicle.", L"A vida de cada soldado e veículo.",
      L"La vida de cada soldado y vehículo.", L"Здоровье каждого солдата и техники." } };
const DemoTip tagRange = {
    { L"Distance of names and health bars", L"Distância dos nomes e das barras de vida",
      L"Distancia de los nombres y las barras de vida", L"Дальность имён и полосок здоровья" },
    { L"How far from the camera they show. The right end has no limit.",
      L"Até que distância da câmera eles aparecem. Na ponta direita, sem limite.",
      L"Hasta qué distancia de la cámara aparecen. En el extremo derecho, sin límite.",
      L"На каком расстоянии от камеры они видны. У правого края ограничения нет." } };

const DemoText keyWord = { L"Shortcut", L"Atalho", L"Atajo", L"Горячая клавиша" };
const DemoText keysWord = { L"Shortcuts", L"Atalhos", L"Atajos", L"Горячие клавиши" };
const DemoText orWord = { L"or", L"ou", L"o", L"или" };
const DemoText andWord = { L"and", L"e", L"y", L"и" };
const DemoText keySpace = { L"Space", L"Espaço", L"Espacio", L"Пробел" };
const DemoText keyUp = { L"up arrow", L"seta para cima", L"flecha arriba", L"стрелка вверх" };
const DemoText keyDown = { L"down arrow", L"seta para baixo", L"flecha abajo", L"стрелка вниз" };
const DemoText keyLeft = { L"left arrow", L"seta para a esquerda", L"flecha izquierda", L"стрелка влево" };
const DemoText keyRight = { L"right arrow", L"seta para a direita", L"flecha derecha", L"стрелка вправо" };
const DemoText keyLeftShift = { L"Left Shift", L"Shift esquerdo", L"Shift izquierdo", L"левый Shift" };
const DemoText keyRightShift = { L"Right Shift", L"Shift direito", L"Shift derecho", L"правый Shift" };
const DemoText keyLeftCtrl = { L"Left Ctrl", L"Ctrl esquerdo", L"Ctrl izquierdo", L"левый Ctrl" };
const DemoText keyRightCtrl = { L"Right Ctrl", L"Ctrl direito", L"Ctrl derecho", L"правый Ctrl" };
const DemoText keyLeftAlt = { L"Left Alt", L"Alt esquerdo", L"Alt izquierdo", L"левый Alt" };
const DemoText keyRightAlt = { L"Right Alt", L"Alt direito", L"Alt derecho", L"правый Alt" };
const DemoText mouseLeft = { L"left mouse button", L"botão esquerdo do mouse", L"botón izquierdo del ratón",
    L"левая кнопка мыши" };
const DemoText mouseRight = { L"right mouse button", L"botão direito do mouse", L"botón derecho del ratón",
    L"правая кнопка мыши" };
const DemoText mouseMiddle = { L"middle mouse button", L"botão do meio do mouse", L"botón central del ratón",
    L"средняя кнопка мыши" };
const DemoText mouseButton = { L"mouse button", L"botão do mouse", L"botón del ratón", L"кнопка мыши" };
const DemoText wheelUp = { L"mouse wheel up", L"roda do mouse para cima", L"rueda del ratón arriba",
    L"колёсико мыши вверх" };
const DemoText wheelDown = { L"mouse wheel down", L"roda do mouse para baixo", L"rueda del ratón abajo",
    L"колёсико мыши вниз" };

} // namespace demoTexts
} // namespace hud
} // namespace hfe
} // namespace dice
