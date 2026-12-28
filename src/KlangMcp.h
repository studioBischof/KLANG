#pragma once

// KLANG-specific MCP tool surface (local HTTP server on 127.0.0.1:61170).
// Owned by MacroSixAudioProcessor; the server runs while mcpEnabled is true and
// stops cleanly with the processor.

#include "McpServer.h"

#include <memory>

class MacroSixAudioProcessor;

class KlangMcp
{
public:
    static constexpr int kDefaultPort = 61170;

    explicit KlangMcp(MacroSixAudioProcessor& processorIn);
    ~KlangMcp();

    bool setEnabled(bool enabled);
    bool isEnabled() const { return server.isRunning(); }
    int getPort() const { return server.isRunning() ? server.getPort() : kDefaultPort; }
    juce::String getUrl() const
    {
        if (server.isRunning())
            return server.getUrl();

        return "http://127.0.0.1:" + juce::String(kDefaultPort) + "/mcp";
    }
    juce::String getStatusText() const;

    static bool readEnabledFromGuiState();
    static void writeEnabledToGuiState(bool enabled);

    // Direct synchronous tool call for tests/harness (no HTTP round trip).
    klangmcp::ToolResult handleToolForTests(const juce::String& name,
                                            const juce::var& arguments);

private:
    std::vector<klangmcp::Tool> buildTools() const;
    klangmcp::ToolResult callTool(const juce::String& name,
                                  const juce::var& arguments);
    klangmcp::ToolResult callToolOnMessageThread(const juce::String& name,
                                                 const juce::var& arguments);

    MacroSixAudioProcessor& processor;
    klangmcp::HttpServer server;
    juce::String lastError;
};
