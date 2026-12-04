// [CHOSEN, not recovered] OpenBF2 addition for demo checkpoints: see DemoStateDump.h.

#include "DemoStateDump.h"

#include "../../Core/Ids.h"
#include "../../Core/System.h"                         // WorldPref::getTickCount
#include "../../IO/Network/INetworkable.h"
#include "../../IO/Network/INetworkableObject.h"
#include "../../IO/Network/NetworkManager.h"
#include "../../Scene/Object/PlayerManager.h"
#include "../../Scene/Object/PlayerScoreData.h"
#include "../IGameLogic.h"
#include "../Objects/IObject.h"
#include "../Objects/IObjectComponent.h"
#include "../Objects/IObjectTemplate.h"
#include "../Objects/IPlayer.h"
#include "../Objects/GameLogicComp/IArmorGLComp.h"

#include <cmath>
#include <cstdio>
#include <list>
#include <map>
#include <string>

namespace dice {
namespace hfe {

namespace {

const char* templateName(world::IObject* object)
{
    const world::IObjectTemplate* const templ = object ? object->getTemplate() : 0;
    return templ ? templ->getName().c_str() : "-";
}

int netIdOf(world::IObject* object)
{
    io::INetworkable* const networkable = object ? object->getNetworkable() : 0;
    return networkable ? static_cast<int>(networkable->m_networkableId) : -1;
}

// Rounded to a tenth, with -0.0 folded into 0.0 so it prints the same.
double tenth(float value)
{
    const double rounded = std::floor(static_cast<double>(value) * 10.0 + 0.5) / 10.0;
    return rounded == 0.0 ? 0.0 : rounded;
}

}

bool writeDemoStateDump(const char* path)
{
    std::FILE* const file = std::fopen(path, "w");
    if (!file)
        return false;

    std::fprintf(file, "tick %d\n", WorldPref::getTickCount());
    if (gameLogic)
        std::fprintf(file, "tickets %d %d\n", gameLogic->getTicketState(1),
                     gameLogic->getTicketState(2));

    // Players by id.
    std::map<int, world::IPlayer*> players;
    if (world::playerManager)
    {
        const std::list<world::IPlayer*>& list = world::playerManager->getPlayers();
        for (std::list<world::IPlayer*>::const_iterator it = list.begin(); it != list.end(); ++it)
            if (*it)
                players[(*it)->getId()] = *it;
    }
    for (std::map<int, world::IPlayer*>::const_iterator it = players.begin(); it != players.end();
         ++it)
    {
        world::IPlayer* const player = it->second;
        world::PlayerScoreData* const score = player->getScoreData();
        world::IObject* const vehicle = player->getVehicle();
        std::fprintf(file, "player %d '%s' team %d squad %d leader %d commander %d alive %d mandown %d "
                     "kit %d vehicle %d '%s' score %d/%d/%d/%d/%d/%d/%d rank %d\n",
                     player->getId(), player->getName().c_str(), player->getTeam(),
                     player->getSquadId(), player->getIsSquadLeader() ? 1 : 0,
                     player->getIsCommander() ? 1 : 0, player->getIsAlive() ? 1 : 0,
                     player->getIsManDown() ? 1 : 0, player->getKit(), netIdOf(vehicle),
                     templateName(vehicle), score ? score->m_score : 0,
                     score ? score->m_field04 : 0, score ? score->m_field08 : 0,
                     score ? score->m_field0C : 0, score ? score->m_field10 : 0,
                     score ? score->m_field14 : 0, score ? score->m_field18 : 0,
                     score ? score->m_rank : 0);
    }

    // Networked objects by id (the descriptor map is already ordered by id).
    if (io::networkManager)
    {
        std::map<unsigned short, io::NetworkableDescriptor*>& descriptors =
            io::networkManager->getDescriptorMap();
        for (std::map<unsigned short, io::NetworkableDescriptor*>::iterator it = descriptors.begin();
             it != descriptors.end(); ++it)
        {
            io::NetworkableDescriptor* const descriptor = it->second;
            io::INetworkable* const networkable =
                descriptor ? descriptor->properties[0].networkables[0] : 0;
            if (!networkable)
            {
                std::fprintf(file, "net %u (no networkable)\n", static_cast<unsigned>(it->first));
                continue;
            }
            world::IObject* const object = networkable->m_networkableObject
                ? networkable->m_networkableObject->m_object : 0;
            if (!object)
            {
                std::fprintf(file, "net %u ghost %d (no object)\n", static_cast<unsigned>(it->first),
                             networkable->m_ghostActive ? 1 : 0);
                continue;
            }
            const Vec3& position = object->getAbsolutePosition();
            double hitPoints = -1.0;
            if (world::IObjectComponent* const armor = object->getArmorComponent())
            {
                world::IArmorGLComp* const armorGL = static_cast<world::IArmorGLComp*>(
                    armor->queryInterface(world::IID_IArmorGLComp));
                if (armorGL)
                    hitPoints = std::floor(static_cast<double>(armorGL->getHitPoints()) + 0.5);
            }
            std::fprintf(file, "net %u '%s' ghost %d flags %x parent %d pos %.1f %.1f %.1f hp %.0f\n",
                         static_cast<unsigned>(it->first), templateName(object),
                         networkable->m_ghostActive ? 1 : 0, object->getFlags(),
                         netIdOf(object->getParent()), tenth(position.x), tenth(position.y),
                         tenth(position.z), hitPoints);
        }
    }

    std::fclose(file);
    return true;
}

} // namespace hfe
} // namespace dice
