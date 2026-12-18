#include "features/recorder/ProjectExportBatch.h"

#include <algorithm>
#include <set>

namespace cyfrin
{
juce::Result validateDeliveries(const RecordingProject& project, std::span<const ProjectDelivery> rows)
{
    using Source = ProjectDelivery::Source;
    if (rows.empty())
        return juce::Result::fail("Enable an export row.");
    std::set<juce::String> names;
    for (const auto& row : rows)
    {
        const auto name = row.output.getFileName();
        const auto parent = row.output.getParentDirectory();
        if (name.isEmpty() || name.length() > 180 || name != juce::File::createLegalFileName(name)
            || !parent.isDirectory() || parent.isSymbolicLink())
            return juce::Result::fail("Choose an existing folder and a valid filename.");
        if (row.output.exists() || row.output.isSymbolicLink() || !names.insert(row.output.getFullPathName().toLowerCase()).second)
            return juce::Result::fail("Name already in use: " + name);
        if (row.range.start < 0 || row.range.start >= row.range.end || row.range.end > project.end()
            || row.tailMilliseconds < 0 || row.tailMilliseconds > 10000)
            return juce::Result::fail("Invalid region or tail for " + name);
        if (row.source < Source::master || row.source > Source::dry
            || (row.stems() && row.bits != (row.source == Source::dry ? 32 : 24))
            || (!row.stems() && !(row.output.hasFileExtension("wav") && (row.bits == 16 || row.bits == 24 || row.bits == 32))
                && !(row.output.hasFileExtension("flac") && row.bits == 24)))
            return juce::Result::fail("Unsupported delivery format for " + name);
        const auto hasSource = std::ranges::any_of(project.tracks, [&](const auto& lane)
        {
            if (row.source == Source::dry && lane.role != ProjectTrackRole::dry)
                return false;
            if (row.source == Source::backing && lane.role != ProjectTrackRole::backing)
                return false;
            if (row.source == Source::hall && lane.automation.send == 0
                && !(lane.automation.read && std::ranges::any_of(lane.automation.points, [](auto p) { return p.send > 0; })))
                return false;
            return std::ranges::any_of(lane.clips, [&](const auto& clip) { return !clip.mute && project.isActive(clip); });
        });
        if (!hasSource)
            return juce::Result::fail("No matching audio for " + name);
    }
    return juce::Result::ok();
}

juce::Result exportProjectBatch(const RecordingProject& project, std::span<const ProjectDelivery> rows,
                                const ExportControl& control)
{
    using Source = ProjectDelivery::Source;
    if (const auto result = validateDeliveries(project, rows); result.failed())
        return result;
    for (std::size_t i = 0; i < rows.size(); ++i)
    {
        const auto& row = rows[i];
        const ExportControl progress { control.canceled, [&](float value)
        {
            if (control.progress)
                control.progress((static_cast<float>(i) + value) / static_cast<float>(rows.size()));
        } };
        const auto render = [&]() -> juce::Result
        {
            if (row.stems())
            {
                ProjectStemExportOptions settings;
                settings.combineGroups = row.source == Source::groups;
                settings.dryOnly = row.source == Source::dry;
                settings.tailMilliseconds = row.tailMilliseconds;
                settings.folderName = row.output.getFileName();
                return exportProjectStems(project, row.output.getParentDirectory(), progress, row.range, settings);
            }
            ProjectMixExportOptions settings;
            settings.tailMilliseconds = row.tailMilliseconds;
            if (row.source == Source::master)
                return exportProjectMix(project, row.output, row.bits, progress, row.range, settings);
            auto isolated = project;
            if (row.source == Source::hall)
            {
                isolated.masterProtection = {};
                isolated.masterGainDb = 0;
                isolated.masterMute = false;
                settings.returnOnly = true;
            }
            else
            {
                for (auto& group : isolated.groups)
                    group.solo = false;
                for (auto& track : isolated.tracks)
                {
                    track.solo = false;
                    track.mute = track.role != ProjectTrackRole::backing;
                }
            }
            return exportProjectMix(isolated, row.output, row.bits, progress, row.range, settings);
        };
        if (auto result = render(); result.failed())
            return juce::Result::fail(row.output.getFileName() + " | " + result.getErrorMessage());
    }
    return juce::Result::ok();
}
} // namespace cyfrin
