#include "core/graph/RoutingTemplates.h"
#include "features/amplifiers/AmpModel.h"

#include <stdexcept>

namespace cyfrin
{
RoutingRig routingTemplate(RoutingTemplate choice)
{
    using Kind = PathGraph::Kind;
    RoutingRig result;
    PathGraph graph;
    const auto add = [&](Slot slot)
    {
        graph.insert(graph.size, Kind::effect, static_cast<unsigned>(slot));
    };
    const auto lane = [&](unsigned port, const char* name)
    {
        graph.insert(graph.size, Kind::path, port);
        std::copy_n(name, std::min(std::char_traits<char>::length(name), graph.strips[port].name.size() - 1),
                    graph.strips[port].name.begin());
    };
    const auto split = [&] { graph.insert(graph.size, Kind::split, 0); };
    const auto merge = [&] { graph.insert(graph.size, Kind::merge, 0); };
    switch (choice)
    {
        case RoutingTemplate::classic:
            for (auto slot : { Slot::gate, Slot::drive, Slot::amp, Slot::cabinet, Slot::delay, Slot::reverb })
                add(slot);
            break;
        case RoutingTemplate::dual:
        case RoutingTemplate::triple:
        case RoutingTemplate::quad:
            split();
            lane(0, "British");
            result.first[index(Param::ampModel)] = static_cast<float>(AmpModel::rookwell);
            add(Slot::amp);
            add(Slot::cabinet);
            lane(1, "Clean");
            result.second[index(Param::ampModel)] = static_cast<float>(AmpModel::sterling);
            add(Slot::amp2);
            add(Slot::cabinet2);
            if (choice != RoutingTemplate::dual)
            {
                lane(2, "Lead");
                graph.setRig(2, 1);
                graph.strips[2].model = unsigned(AmpModel::loxley);
            }
            if (choice == RoutingTemplate::quad)
            {
                lane(3, "Heavy");
                graph.setRig(3, 2);
                graph.strips[3].model = unsigned(AmpModel::ironwake);
            }
            merge();
            break;
        case RoutingTemplate::wetDryWet:
        case RoutingTemplate::ambient:
            add(Slot::amp);
            add(Slot::cabinet);
            split();
            lane(0, "Wet delay");
            add(Slot::digitalDelay);
            result.first[index(Param::digitalDelayMix)] = 100;
            lane(1, "Direct tone");
            lane(2, "Wet reverb");
            add(choice == RoutingTemplate::ambient ? Slot::ambientReverb : Slot::plateReverb);
            result.first[index(choice == RoutingTemplate::ambient ? Param::ambientMix : Param::plateMix)] = 100;
            graph.groups[0].compensate = false;
            graph.strips[0].pan = -1;
            graph.strips[2].pan = 1;
            graph.strips[0].gainDb = graph.strips[2].gainDb = -9;
            merge();
            break;
        case RoutingTemplate::cabinets:
            add(Slot::amp);
            split();
            lane(0, "Foundry");
            add(Slot::cabinet);
            lane(1, "Anvil");
            add(Slot::cabinet2);
            merge();
            break;
        case RoutingTemplate::distortion:
            split();
            lane(0, "Overdrive");
            add(Slot::transparentOverdrive);
            lane(1, "Distortion");
            add(Slot::drive);
            merge();
            add(Slot::amp);
            add(Slot::cabinet);
            break;
        case RoutingTemplate::compression:
            split();
            lane(0, "Direct");
            lane(1, "Compressed");
            add(Slot::compressor);
            merge();
            break;
        case RoutingTemplate::bass:
            split();
            graph.groups[0].mode = PathGraph::Mode::frequency;
            lane(0, "Low");
            add(Slot::compressor);
            lane(1, "High");
            add(Slot::drive);
            merge();
            break;
    }
    if (!result.chain.setGraph(graph))
        throw std::logic_error("Invalid routing template");
    for (auto slot : result.chain.order)
        if (result.chain.contains(slot))
            (isDuplicate(slot) ? result.second : result.first)[index(effectSwitches[unsigned(effectOf(slot))])] = 1;
    return result;
}
} // namespace cyfrin
