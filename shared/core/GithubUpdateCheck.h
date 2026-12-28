#pragma once

// Shared GitHub latest-release check for the Settings overlay (KLANG and
// SCHLAG). The network request runs on a short-lived background thread so the
// message thread never blocks; failures are silent (no update notice).

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>

#include <array>
#include <atomic>
#include <functional>
#include <thread>
#include <utility>

namespace klangupdate
{
inline juce::String stripVersionPrefix(juce::String version)
{
    version = version.trim();

    while (version.startsWithIgnoreCase("v"))
        version = version.substring(1);

    return version;
}

struct ParsedVersion
{
    std::array<int, 4> numbers { 0, 0, 0, 0 };
    juce::String suffix;
};

inline ParsedVersion parseVersion(juce::String version)
{
    ParsedVersion parsed;
    version = stripVersionPrefix(version);

    // Split off pre-release/build suffixes ("1.2.3-rc1", "1.2.3+meta").
    const int suffixPos = version.indexOfAnyOf("-+");

    if (suffixPos >= 0)
    {
        parsed.suffix = version.substring(suffixPos + 1);
        version = version.substring(0, suffixPos);
    }

    juce::StringArray parts;
    parts.addTokens(version, ".", "");

    for (int i = 0; i < (int) parsed.numbers.size() && i < parts.size(); ++i)
        parsed.numbers[(size_t) i] = parts[i].getIntValue();

    return parsed;
}

// Returns <0 when a is older than b, 0 when equal, >0 when newer.
inline int compareVersions(const juce::String& a, const juce::String& b)
{
    const auto pa = parseVersion(a);
    const auto pb = parseVersion(b);

    for (size_t i = 0; i < pa.numbers.size(); ++i)
    {
        if (pa.numbers[i] != pb.numbers[i])
            return pa.numbers[i] < pb.numbers[i] ? -1 : 1;
    }

    // Stable release sorts after a pre-release of the same core version.
    const bool aPre = pa.suffix.isNotEmpty();
    const bool bPre = pb.suffix.isNotEmpty();

    if (aPre != bPre)
        return aPre ? -1 : 1;

    return pa.suffix.compareIgnoreCase(pb.suffix);
}

// Extracts the newest release tag from GitHub's Atom feed
// (https://github.com/<owner>/<repo>/releases.atom). The feed is the regular
// web endpoint, so unlike the REST API it is not subject to the 60 requests
// per hour unauthenticated IP limit (which shared NAT addresses exhaust
// quickly), and it needs no token in the plugin.
inline juce::String latestTagFromAtomFeed(const juce::String& xmlText)
{
    const int entryStart = xmlText.indexOf("<entry>");

    if (entryStart < 0)
        return {};

    const int entryEnd = xmlText.indexOf(entryStart, "</entry>");
    const auto entry = xmlText.substring(
        entryStart, entryEnd < 0 ? xmlText.length() : entryEnd);

    int linkPos = 0;

    while ((linkPos = entry.indexOf(linkPos, "<link")) >= 0)
    {
        const int linkEnd = entry.indexOf(linkPos, ">");

        if (linkEnd < 0)
            break;

        const auto link = entry.substring(linkPos, linkEnd);

        if (link.containsIgnoreCase("rel=\"alternate\"")
            || link.containsIgnoreCase("rel='alternate'"))
        {
            const int hrefPos = link.indexOfIgnoreCase("href=");

            if (hrefPos >= 0)
            {
                auto href = link.substring(hrefPos + 5).trim();

                if (href.startsWithIgnoreCase("\"")
                    || href.startsWithIgnoreCase("'"))
                    href = href.substring(1);

                const int quoteEnd = href.indexOfAnyOf("\"'");

                if (quoteEnd >= 0)
                    href = href.substring(0, quoteEnd);

                const int tagPos = href.lastIndexOf("/tag/");

                if (tagPos >= 0)
                    return href.substring(tagPos + 5).trim();
            }
        }

        linkPos = linkEnd;
    }

    return {};
}

inline juce::String latestTagFromJson(const juce::String& jsonText)
{
    const auto parsed = juce::JSON::parse(jsonText);

    if (auto* obj = parsed.getDynamicObject())
    {
        auto tag = obj->getProperty("tag_name").toString().trim();

        if (tag.isEmpty())
            tag = obj->getProperty("name").toString().trim();

        return tag;
    }

    return {};
}

inline juce::String fetchLatestReleaseTag(const juce::String& repo,
                                          int timeoutMs = 4000)
{
    // Atom feed first: the web endpoint is not rate-limited per IP, so the
    // check keeps working when the anonymous GitHub API quota is exhausted.
    {
        const juce::URL atomUrl("https://github.com/" + repo
                                + "/releases.atom");
        const auto atomOptions =
            juce::URL::InputStreamOptions(
                juce::URL::ParameterHandling::inAddress)
                .withConnectionTimeoutMs(timeoutMs)
                .withNumRedirectsToFollow(3)
                .withExtraHeaders(
                    "User-Agent: KLANG-Updater\r\n"
                    "Accept: application/atom+xml\r\n");

        if (auto stream = atomUrl.createInputStream(atomOptions))
        {
            const auto tag =
                latestTagFromAtomFeed(stream->readEntireStreamAsString());

            if (tag.isNotEmpty())
                return tag;
        }
    }

    // REST API fallback (JSON).
    const juce::URL url("https://api.github.com/repos/" + repo
                        + "/releases/latest");
    const auto options =
        juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
            .withConnectionTimeoutMs(timeoutMs)
            .withNumRedirectsToFollow(3)
            .withExtraHeaders(
                "User-Agent: KLANG-Updater\r\n"
                "Accept: application/vnd.github+json\r\n");

    if (auto stream = url.createInputStream(options))
        return latestTagFromJson(stream->readEntireStreamAsString());

    return {};
}

// Fetches the latest release tag once and invokes the callback on the message
// thread only when it is newer than the running version. Callbacks should use
// a SafePointer/weak owner check because they arrive asynchronously.
class GithubUpdateChecker
{
public:
    using Callback = std::function<void(const juce::String& latestTag)>;

    GithubUpdateChecker() = default;

    ~GithubUpdateChecker() { stop(); }

    void check(const juce::String& repo, const juce::String& currentVersion,
               Callback callback)
    {
        stop();
        stopFlag.store(false, std::memory_order_release);

        thread = std::thread(
            [this, repo, currentVersion, callback = std::move(callback)]() mutable
            {
                const auto tag = fetchLatestReleaseTag(repo);

                if (stopFlag.load(std::memory_order_acquire) || tag.isEmpty())
                    return;

                if (compareVersions(tag, currentVersion) <= 0)
                    return;

                if (callback == nullptr)
                    return;

                juce::MessageManager::callAsync(
                    [callback = std::move(callback), tag]() mutable
                    {
                        if (callback != nullptr)
                            callback(tag);
                    });
            });
    }

    void stop()
    {
        stopFlag.store(true, std::memory_order_release);

        if (thread.joinable())
            thread.join();
    }

private:
    std::thread thread;
    std::atomic<bool> stopFlag { false };
};
} // namespace klangupdate
