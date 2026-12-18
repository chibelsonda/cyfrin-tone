#include "core/graph/PathGraph.h"
#include "features/amplifiers/AmpModel.h"

#include <cmath>
#include <iomanip>
#include <locale>
#include <sstream>

namespace cyfrin
{
PathGraph::RigControls PathGraph::defaultRigControls() noexcept
{
    RigControls result {};
    for (unsigned i = 0; i < rigParams.size(); ++i)
        result[i] = parameters[index(rigParams[i])].initial;
    return result;
}

bool PathGraph::hasBlend() const noexcept
{
    return active() && std::ranges::any_of(groups, [](const Group& group)
    {
        return group.mode == Mode::blend || group.mode == Mode::equalPower;
    });
}

bool PathGraph::sameTopology(const PathGraph& other) const noexcept
{
    if (size != other.size || !std::equal(nodes.begin(), nodes.begin() + size, other.nodes.begin()))
        return false;
    for (unsigned i = 0; i < maxPaths; ++i)
        if (strips[i].rig != other.strips[i].rig || strips[i].offset != other.strips[i].offset)
            return false;
    for (unsigned i = 0; i < maxGroups; ++i)
        if (groups[i].mode != other.groups[i].mode)
            return false;
    return true;
}

bool PathGraph::valid(const RackOrder& order, SlotMask installed) const noexcept
{
    if (!active())
        return true;
    if (size > nodes.size() || installed.count() > maxProcessors)
        return false;
    struct Level { unsigned group, count = 0, width = 0, lane = 1, port = maxPaths; };
    // Each assigned voice must visit its amp and cabinet exactly once on its own lane.
    std::array<unsigned, maxPaths> stagesSeen {};
    std::array<Level, maxGroups> stack {};
    std::array<bool, maxGroups> used {};
    std::array<bool, maxPaths> ports {};
    std::array<bool, 2> rigs {};
    unsigned depth = 0, next = 0;
    SlotMask members;
    bool hasSplit = false;
    const auto range = [](float value, float low, float high) { return value >= low && value <= high; };
    for (unsigned i = 0; i < size; ++i)
    {
        const auto [kind, id] = nodes[i];
        if (depth && !stack[depth - 1].count && kind != Kind::path)
            return false;
        switch (kind)
        {
            case Kind::effect:
                while (next < slotCount && !installed.test(index(order[next])))
                    ++next;
                if (next == slotCount || index(order[next]) != id)
                    return false;
                members |= slotBit(order[next++]);
                break;
            case Kind::amp:
            case Kind::cabinet:
                if (!depth || id >= maxPaths || stack[depth - 1].port != id || !strips[id].rig
                    || stagesSeen[id] != (kind == Kind::amp ? 0u : 1u))
                    return false;
                ++stagesSeen[id];
                break;
            case Kind::split:
            {
                if (id >= maxGroups || used[id])
                    return false;
                const auto& g = groups[id];
                if (g.mode > Mode::loop || !range(g.frequency, 40, 8000)
                    || !range(g.trimDb, -90, 12) || !range(g.mix, 0, 1))
                    return false;
                used[id] = hasSplit = true;
                stack[depth++] = { id };
                break;
            }
            case Kind::path:
            {
                if (!depth || id >= maxPaths || ports[id])
                    return false;
                ports[id] = true;
                auto& level = stack[depth - 1];
                if (level.count++)
                    level.width += level.lane;
                level.lane = 1;
                level.port = id;
                const auto& s = strips[id];
                if (s.name.back() || s.offset > 2048 || !range(s.gainDb, -90, 12) || !range(s.pan, -1, 1)
                    || !range(s.sendDb, -90, 12) || s.rig > rigs.size() || s.model >= ampModelNames.size()
                    || !range(s.drive, 0, 100) || !range(s.master, -24, 6) || !range(s.cabLevel, -24, 12))
                    return false;
                if (s.rig && std::exchange(rigs[s.rig - 1], true))
                    return false;
                if (groups[level.group].mode == Mode::loop && level.count == 1
                    && (s.rig || i + 1 == size || nodes[i + 1].kind != Kind::path))
                    return false;
                break;
            }
            case Kind::merge:
            {
                if (!depth)
                    return false;
                const auto& level = stack[--depth];
                const auto width = level.width + level.lane;
                if (id != level.group || level.count < 2 || width > maxWidth
                    || (level.count != 2 && groups[id].mode != Mode::parallel))
                    return false;
                if (depth)
                    stack[depth - 1].lane = std::max(stack[depth - 1].lane, width);
                break;
            }
            default: return false;
        }
    }
    for (const auto& controls : rigControls)
        for (unsigned i = 0; i < controls.size(); ++i)
        {
            const auto& p = parameters[index(rigParams[i])];
            if (!range(controls[i], p.minimum, p.maximum))
                return false;
        }
    for (const auto& mapping : mappings)
        if (mapping.target > Target::mix || mapping.port >= maxPaths
            || (mapping.target != Target::none && !ports[mapping.port]))
            return false;
    unsigned available = 0;
    for (unsigned i = 0; i < maxPaths; ++i)
        if (ports[i])
        {
            if (strips[i].rig && stagesSeen[i] != 2)
                return false;
            available |= 1u << i;
        }
    for (unsigned i = 0; i < maxGroups; ++i)
        if (used[i])
            available |= 1u << (maxPaths + i);
    if (recordingMask & ~available)
        return false;
    const auto stages = installed.count() + 2 * std::ranges::count(rigs, true);
    return !depth && hasSplit && members == installed && stages <= maxProcessors;
}

unsigned PathGraph::find(Kind kind, unsigned id) const noexcept
{
    for (unsigned i = 0; i < size; ++i)
        if (nodes[i].kind == kind && nodes[i].id == id)
            return i;
    return size;
}

unsigned PathGraph::endOfPath(unsigned start) const noexcept
{
    for (auto i = start + 1; i < size; ++i)
    {
        if (nodes[i].kind == Kind::split)
            i = find(Kind::merge, nodes[i].id);
        else if (nodes[i].kind == Kind::path || nodes[i].kind == Kind::merge)
            return i;
    }
    return size;
}

std::string PathGraph::label(unsigned id) const
{
    return strips[id].name.front() ? std::string(strips[id].name.data()) : std::string("Path ") + char('A' + id);
}

bool PathGraph::insert(unsigned at, Kind kind, unsigned id) noexcept
{
    if (size >= nodes.size() || at > size || id > 255)
        return false;
    std::move_backward(nodes.begin() + at, nodes.begin() + size, nodes.begin() + size + 1);
    nodes[at] = { kind, static_cast<unsigned char>(id) };
    ++size;
    return true;
}

void PathGraph::erase(unsigned first, unsigned last) noexcept
{
    if (first >= last || last > size)
        return;
    std::move(nodes.begin() + last, nodes.begin() + size, nodes.begin() + first);
    size -= last - first;
    std::fill(nodes.begin() + size, nodes.end(), Node {});
}

void PathGraph::discard(unsigned first, unsigned last) noexcept
{
    if (last > size)
        return;
    for (auto i = first; i < last; ++i)
    {
        const auto [kind, id] = nodes[i];
        if (kind == Kind::path)
        {
            strips[id] = {};
            recordingMask &= ~(1u << id);
            for (auto& mapping : mappings)
                if (mapping.port == id)
                    mapping = {};
        }
        if (kind == Kind::split)
        {
            groups[id] = {};
            recordingMask &= ~(1u << (maxPaths + id));
        }
    }
    erase(first, last);
}

bool PathGraph::setRig(unsigned port, unsigned rig) noexcept
{
    const auto at = find(Kind::path, port);
    if (port >= maxPaths || at == size || rig > rigControls.size() || strips[port].rig == rig)
        return false;
    if (!rig)
    {
        const auto cab = find(Kind::cabinet, port);
        const auto amp = find(Kind::amp, port);
        if (cab == size || amp >= cab)
            return false;
        erase(cab, cab + 1);
        erase(amp, amp + 1);
    }
    else
    {
        if (strips[port].rig || size + 2 > nodes.size())
            return false;
        insert(at + 1, Kind::amp, port);
        insert(at + 2, Kind::cabinet, port);
    }
    strips[port].rig = rig;
    return true;
}

bool PathGraph::addLoop(unsigned afterAmp) noexcept
{
    if (!split(afterAmp, afterAmp, 2, Mode::loop))
        return false;
    std::copy_n("Direct", 7, strips[nodes[afterAmp + 1].id].name.begin());
    std::copy_n("Post-amp FX", 12, strips[nodes[afterAmp + 2].id].name.begin());
    return true;
}

bool PathGraph::addPath(unsigned group) noexcept
{
    const auto end = find(Kind::merge, group);
    if (end == size || groups[group].mode != Mode::parallel)
        return false;
    for (unsigned id = 0; id < maxPaths; ++id)
        if (find(Kind::path, id) == size)
        {
            strips[id] = {};
            return insert(end, Kind::path, id);
        }
    return false;
}

bool PathGraph::split(unsigned begin, unsigned end, unsigned count, Mode mode) noexcept
{
    if (begin > end || end > size || count < 2 || count > maxWidth || size + count + 2 > nodes.size()
        || (mode != Mode::parallel && count != 2))
        return false;
    unsigned group = 0;
    while (group < maxGroups && find(Kind::split, group) != size)
        ++group;
    if (group == maxGroups)
        return false;
    auto copy = *this;
    copy.groups[group] = {};
    copy.insert(end, Kind::merge, group);
    copy.insert(begin, Kind::split, group);
    for (unsigned i = 0; i < count; ++i)
        if (!copy.addPath(group))
            return false;
    // Keep the original sequence on the first port.
    std::rotate(copy.nodes.begin() + begin + 1, copy.nodes.begin() + end + 1, copy.nodes.begin() + end + 2);
    copy.groups[group].mode = mode;
    *this = copy;
    return true;
}

void PathGraph::automate(const Values& controls) noexcept
{
    for (unsigned m = 0; m < mappings.size(); ++m)
    {
        const auto [target, port] = mappings[m];
        if (target == Target::none)
            continue;
        const auto raw = controls[index(Param::routeMacroA) + m];
        const auto value = std::isfinite(raw) ? std::clamp(raw * 0.01f, 0.0f, 1.0f) : 0.5f;
        auto& strip = strips[port];
        const auto db = value < 0.5f ? 180 * value - 90 : 24 * value - 12;
        switch (target)
        {
            case Target::gain: strip.gainDb = db; break;
            case Target::pan: strip.pan = 2 * value - 1; break;
            case Target::mute: strip.mute = value > 0.5f; break;
            case Target::bypass: strip.bypass = value > 0.5f; break;
            case Target::send: strip.sendDb = db; break;
            case Target::trim:
            case Target::mix:
            {
                auto end = endOfPath(find(Kind::path, port));
                while (end < size && nodes[end].kind == Kind::path)
                    end = endOfPath(end);
                if (end < size)
                {
                    auto& group = groups[nodes[end].id];
                    if (target == Target::trim)
                        group.trimDb = db;
                    else
                        group.mix = value;
                }
                break;
            }
            case Target::none: break;
        }
    }
}

std::string PathGraph::encode() const
{
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::setprecision(std::numeric_limits<float>::max_digits10) << 3 << ' ' << size;
    for (unsigned i = 0; i < size; ++i)
    {
        const auto [kind, id] = nodes[i];
        out << ' ' << unsigned(kind) << ' ' << unsigned(id);
        if (kind == Kind::split)
        {
            const auto& g = groups[id];
            out << ' ' << unsigned(g.mode) << ' ' << g.trimDb << ' ' << g.frequency << ' ' << g.mix
                << ' ' << g.compensate << ' ' << g.bypass;
        }
        if (kind == Kind::path)
        {
            const auto& s = strips[id];
            out << ' ' << std::quoted(s.name.data()) << ' ' << s.gainDb << ' ' << s.pan << ' ' << s.sendDb
                << ' ' << s.auxiliary << ' ' << s.mute << ' ' << s.solo << ' ' << s.invert << ' ' << s.bypass << ' ' << s.collapsed
                << ' ' << s.rig << ' ' << s.model << ' ' << s.offset << ' ' << s.drive << ' ' << s.master << ' ' << s.cabLevel;
        }
    }
    for (const auto& mapping : mappings)
        out << ' ' << unsigned(mapping.target) << ' ' << mapping.port;
    out << ' ' << recordingMask;
    for (const auto& controls : rigControls)
        for (const auto value : controls)
            out << ' ' << value;
    return out.str();
}

std::optional<PathGraph> PathGraph::decode(std::string_view data)
{
    if (data.size() > 8192)
        return {};
    std::istringstream in { std::string(data) };
    in.imbue(std::locale::classic());
    PathGraph result;
    unsigned version, count;
    if (!(in >> version >> count) || (version < 1 || version > 3) || !count || count > result.nodes.size())
        return {};
    for (unsigned i = 0; i < count; ++i)
    {
        unsigned type, id;
        if (!(in >> type >> id) || type > unsigned(version < 3 ? Kind::merge : Kind::cabinet) || !result.insert(i, Kind(type), id))
            return {};
        if (Kind(type) == Kind::split)
        {
            if (id >= maxGroups)
                return {};
            auto& g = result.groups[id];
            unsigned mode;
            if (!(in >> mode >> g.trimDb >> g.frequency >> g.mix >> g.compensate >> g.bypass))
                return {};
            g.mode = Mode(mode);
        }
        if (Kind(type) == Kind::path)
        {
            if (id >= maxPaths)
                return {};
            auto& s = result.strips[id];
            std::string name;
            if (!(in >> std::quoted(name) >> s.gainDb >> s.pan >> s.sendDb >> s.auxiliary >> s.mute >> s.solo >> s.invert
                     >> s.bypass >> s.collapsed >> s.rig >> s.model >> s.offset >> s.drive >> s.master >> s.cabLevel)
                || name.size() >= s.name.size() || name.find(char(0)) != std::string::npos
                || name.find_first_of("\r\n\t") != std::string::npos)
                return {};
            std::copy(name.begin(), name.end(), s.name.begin());
        }
    }
    for (auto& mapping : result.mappings)
    {
        unsigned target;
        if (!(in >> target >> mapping.port))
            return {};
        mapping.target = Target(target);
    }
    if (!(in >> result.recordingMask))
        return {};
    if (version >= 2)
        for (auto& controls : result.rigControls)
            for (auto& value : controls)
                if (!(in >> value))
                    return {};
    // Versions 1 and 2 implied a pair immediately after the lane's send.
    if (version < 3)
        for (unsigned port = 0; port < maxPaths; ++port)
            if (const auto rig = std::exchange(result.strips[port].rig, 0u))
                if (!result.setRig(port, rig))
                    return {};
    in >> std::ws;
    return in.eof() ? std::optional { result } : std::nullopt;
}
} // namespace cyfrin
