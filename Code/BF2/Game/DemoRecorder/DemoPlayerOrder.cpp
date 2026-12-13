// [CHOSEN, not recovered] OpenBF2 addition, not in BF2.exe or the ELF (see the header).

#include "DemoPlayerOrder.h"

#include "../Objects/IPlayer.h"
#include "../../Scene/Object/PlayerManager.h"

#include <list>

namespace dice {
namespace hfe {

DemoPlayerOrder::DemoPlayerOrder()
    : m_changed(false)
{
}

DemoPlayerOrder& DemoPlayerOrder::get()
{
    static DemoPlayerOrder order;
    return order;
}

void DemoPlayerOrder::clear()
{
    m_entries.clear();
    m_present.clear();
    m_changed = false;
}

const std::vector<int>& DemoPlayerOrder::players()
{
    for (std::size_t i = 0; i < m_entries.size(); ++i)
        m_entries[i].present = false;
    m_present.clear();
    if (!world::playerManager)
        return m_present;

    const std::list<world::IPlayer*>& all = world::playerManager->getPlayers();
    for (std::list<world::IPlayer*>::const_iterator it = all.begin(); it != all.end(); ++it)
    {
        if (!*it)
            continue;
        const int id = (*it)->getId();
        const std::string& name = (*it)->getName();
        std::size_t at = 0;
        while (at < m_entries.size() && !(m_entries[at].id == id && m_entries[at].name == name))
            ++at;
        if (at == m_entries.size())
        {
            if (!m_changed)
                for (at = 0; at < m_entries.size() && m_entries[at].id <= id;)
                    ++at;
            Entry entry;
            entry.id      = id;
            entry.name    = name;
            entry.present = true;
            m_entries.insert(m_entries.begin() + at, entry);
        }
        m_entries[at].present = true;
    }
    for (std::size_t i = 0; i < m_entries.size(); ++i)
        if (m_entries[i].present)
            m_present.push_back(m_entries[i].id);
    return m_present;
}

void DemoPlayerOrder::move(int playerId, int place)
{
    std::size_t from = 0;
    while (from < m_entries.size() && !(m_entries[from].present && m_entries[from].id == playerId))
        ++from;
    if (from == m_entries.size())
        return;
    const Entry entry = m_entries[from];
    m_entries.erase(m_entries.begin() + from);

    // Before the player now at that place, or after the last one.
    std::size_t to = 0;
    std::size_t afterLast = 0;
    for (int before = 0; to < m_entries.size(); ++to)
    {
        if (!m_entries[to].present)
            continue;
        if (before == place)
            break;
        ++before;
        afterLast = to + 1;
    }
    if (to == m_entries.size())
        to = afterLast;
    m_entries.insert(m_entries.begin() + to, entry);
    m_changed = true;
}

} // namespace hfe
} // namespace dice
