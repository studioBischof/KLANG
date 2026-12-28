#pragma once

// Minimal local MCP (Model Context Protocol) server over Streamable HTTP for
// the KLANG / SCHLAG plugins. The server binds to 127.0.0.1 only and handles
// JSON-RPC 2.0 methods: initialize, ping, tools/list, tools/call. Responses
// are plain application/json (supported by Streamable HTTP clients).

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>

#include <array>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <functional>
#include <future>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace klangmcp
{
struct Tool
{
    juce::String name;
    juce::String description;
    juce::var inputSchema;
};

struct ToolResult
{
    bool isError = false;
    juce::String text;
    juce::var structured;

    static ToolResult okText(const juce::String& textIn)
    {
        ToolResult result;
        result.text = textIn;
        return result;
    }

    static ToolResult okJson(const juce::var& value)
    {
        ToolResult result;
        result.structured = value;
        result.text = juce::JSON::toString(value, true);
        return result;
    }

    static ToolResult error(const juce::String& message)
    {
        ToolResult result;
        result.isError = true;
        result.text = message;
        return result;
    }
};

struct ServerCallbacks
{
    juce::String serverName { "Plugin" };
    juce::String serverVersion { "1.0" };
    std::function<std::vector<Tool>()> listTools;
    std::function<ToolResult(const juce::String&, const juce::var&)> callTool;
};

inline juce::var schemaString(const juce::String& description = {})
{
    auto* obj = new juce::DynamicObject();
    obj->setProperty("type", "string");

    if (description.isNotEmpty())
        obj->setProperty("description", description);

    return juce::var(obj);
}

inline juce::var schemaNumber(const juce::String& description = {})
{
    auto* obj = new juce::DynamicObject();
    obj->setProperty("type", "number");

    if (description.isNotEmpty())
        obj->setProperty("description", description);

    return juce::var(obj);
}

inline juce::var schemaBool(const juce::String& description = {})
{
    auto* obj = new juce::DynamicObject();
    obj->setProperty("type", "boolean");

    if (description.isNotEmpty())
        obj->setProperty("description", description);

    return juce::var(obj);
}

inline juce::var schemaArray(const juce::var& items,
                             const juce::String& description = {})
{
    auto* obj = new juce::DynamicObject();
    obj->setProperty("type", "array");
    obj->setProperty("items", items);

    if (description.isNotEmpty())
        obj->setProperty("description", description);

    return juce::var(obj);
}

inline juce::var schemaObject(
    std::initializer_list<std::pair<juce::String, juce::var>> properties,
    std::initializer_list<juce::String> required = {})
{
    auto* obj = new juce::DynamicObject();
    obj->setProperty("type", "object");

    auto* props = new juce::DynamicObject();

    for (const auto& [name, value] : properties)
        props->setProperty(name, value);

    obj->setProperty("properties", juce::var(props));

    if (required.size() > 0)
    {
        juce::Array<juce::var> requiredArray;

        for (const auto& name : required)
            requiredArray.add(name);

        obj->setProperty("required", requiredArray);
    }

    return juce::var(obj);
}

inline juce::var schemaAnyObject(const juce::String& description = {})
{
    auto* obj = new juce::DynamicObject();
    obj->setProperty("type", "object");

    if (description.isNotEmpty())
        obj->setProperty("description", description);

    return juce::var(obj);
}

// Runs a tool operation on the message thread (APVTS / ValueTree / UI state
// must be touched there) and waits up to timeoutMs. Without a MessageManager
// (headless harness) the function runs inline.
inline bool dispatchToMessageThread(std::function<void()> function,
                                    int timeoutMs = 4000)
{
    auto* mm = juce::MessageManager::getInstanceWithoutCreating();

    if (mm == nullptr || mm->isThisTheMessageThread())
    {
        function();
        return true;
    }

    struct State
    {
        std::function<void()> function;
        std::promise<void> promise;
        std::atomic<bool> done { false };
    };

    auto state = std::make_shared<State>();
    state->function = std::move(function);

    if (! juce::MessageManager::callAsync(
            [state]() mutable
            {
                try
                {
                    if (state->function != nullptr)
                        state->function();
                }
                catch (...)
                {
                }

                state->done.store(true, std::memory_order_release);

                try
                {
                    state->promise.set_value();
                }
                catch (...)
                {
                }
            }))
    {
        if (state->function != nullptr)
            state->function();
        return true;
    }

    auto future = state->promise.get_future();

    if (future.wait_for(std::chrono::milliseconds(timeoutMs))
        == std::future_status::ready)
        return true;

    return false;
}

class HttpServer : private juce::Thread
{
public:
    HttpServer() : juce::Thread("KlangMcpServer") {}
    ~HttpServer() override { stop(); }

    bool start(int portNumber, ServerCallbacks callbacksIn)
    {
        stop();

        callbacks = std::move(callbacksIn);
        listener = std::make_unique<juce::StreamingSocket>();

        if (! listener->createListener(portNumber, "127.0.0.1"))
        {
            listener.reset();
            callbacks = {};
            return false;
        }

        actualPort = listener->getBoundPort();

        if (actualPort <= 0)
            actualPort = portNumber;

        running.store(true, std::memory_order_release);
        startThread();
        return true;
    }

    void stop()
    {
        running.store(false, std::memory_order_release);
        signalThreadShouldExit();

        if (listener != nullptr)
            listener->close();

        stopThread(4000);
        listener.reset();
        actualPort = 0;
        callbacks = {};
    }

    bool isRunning() const noexcept
    {
        return running.load(std::memory_order_acquire);
    }

    int getPort() const noexcept { return actualPort; }

    juce::String getUrl() const
    {
        return "http://127.0.0.1:" + juce::String(actualPort) + "/mcp";
    }

    // Protocol entry point, also usable directly from tests.
    static juce::var makeError(const juce::var& id, int code,
                               const juce::String& message)
    {
        auto* obj = new juce::DynamicObject();
        obj->setProperty("jsonrpc", "2.0");
        obj->setProperty("id", id);

        auto* error = new juce::DynamicObject();
        error->setProperty("code", code);
        error->setProperty("message", message);
        obj->setProperty("error", juce::var(error));
        return juce::var(obj);
    }

    static juce::var makeResult(const juce::var& id, const juce::var& result)
    {
        auto* obj = new juce::DynamicObject();
        obj->setProperty("jsonrpc", "2.0");
        obj->setProperty("id", id);
        obj->setProperty("result", result);
        return juce::var(obj);
    }

    static juce::var toolsListResult(const ServerCallbacks& cb)
    {
        juce::Array<juce::var> toolsArray;

        if (cb.listTools != nullptr)
            for (const auto& tool : cb.listTools())
            {
                auto* obj = new juce::DynamicObject();
                obj->setProperty("name", tool.name);
                obj->setProperty("description", tool.description);
                obj->setProperty("inputSchema", tool.inputSchema);
                toolsArray.add(juce::var(obj));
            }

        auto* result = new juce::DynamicObject();
        result->setProperty("tools", toolsArray);
        return juce::var(result);
    }

    static ToolResult callTool(const ServerCallbacks& cb,
                               const juce::String& name,
                               const juce::var& arguments)
    {
        if (cb.callTool == nullptr)
            return ToolResult::error("No tool handler registered");

        try
        {
            return cb.callTool(name, arguments);
        }
        catch (const std::exception& e)
        {
            return ToolResult::error(
                juce::String("Tool failed: ") + e.what());
        }
        catch (...)
        {
            return ToolResult::error("Tool failed with an unknown error");
        }
    }

    static juce::var toolsCallResult(const ToolResult& toolResult)
    {
        juce::Array<juce::var> content;
        auto* text = new juce::DynamicObject();
        text->setProperty("type", "text");
        text->setProperty("text", toolResult.text);
        content.add(juce::var(text));

        auto* result = new juce::DynamicObject();
        result->setProperty("content", content);
        result->setProperty("isError", toolResult.isError);

        if (! toolResult.structured.isVoid())
            result->setProperty("structuredContent", toolResult.structured);

        return juce::var(result);
    }

    // Returns true when the request expects a JSON-RPC response (has an id).
    static bool processRequest(const juce::var& request,
                               const ServerCallbacks& cb,
                               juce::var& responseOut)
    {
        auto* obj = request.getDynamicObject();

        if (obj == nullptr)
        {
            responseOut = makeError(juce::var(), -32600, "Invalid Request");
            return true;
        }

        const auto id = obj->getProperty("id");
        const bool hasId = ! id.isVoid();
        const auto method = obj->getProperty("method").toString();
        const auto params = obj->getProperty("params");

        if (! hasId)
        {
            // Notifications (notifications/initialized, cancelled, ...) need no
            // response; tools/call without an id is not part of MCP.
            responseOut = juce::var();
            return false;
        }

        if (method == "initialize")
        {
            juce::String protocol = "2025-06-18";

            if (auto* paramsObj = params.getDynamicObject())
            {
                const auto requested =
                    paramsObj->getProperty("protocolVersion").toString();

                if (requested.isNotEmpty())
                    protocol = requested;
            }

            auto* result = new juce::DynamicObject();
            result->setProperty("protocolVersion", protocol);

            auto* capabilities = new juce::DynamicObject();
            auto* toolsCap = new juce::DynamicObject();
            toolsCap->setProperty("listChanged", false);
            capabilities->setProperty("tools", juce::var(toolsCap));
            result->setProperty("capabilities", juce::var(capabilities));

            auto* info = new juce::DynamicObject();
            info->setProperty("name", cb.serverName);
            info->setProperty("version", cb.serverVersion);
            result->setProperty("serverInfo", juce::var(info));
            result->setProperty(
                "instructions",
                "Control this audio plugin: inspect/set parameters, load "
                "presets, manage patterns and play notes.");
            responseOut = makeResult(id, juce::var(result));
            return true;
        }

        if (method == "ping")
        {
            responseOut = makeResult(id, juce::var(new juce::DynamicObject()));
            return true;
        }

        if (method == "tools/list")
        {
            responseOut = makeResult(id, toolsListResult(cb));
            return true;
        }

        if (method == "tools/call")
        {
            if (auto* paramsObj = params.getDynamicObject())
            {
                const auto name = paramsObj->getProperty("name").toString();
                const auto arguments = paramsObj->getProperty("arguments");

                if (name.isEmpty())
                {
                    responseOut =
                        makeError(id, -32602, "Missing tool name");
                    return true;
                }

                const auto toolResult = callTool(cb, name, arguments);
                responseOut =
                    makeResult(id, toolsCallResult(toolResult));
                return true;
            }

            responseOut = makeError(id, -32602, "Invalid params");
            return true;
        }

        responseOut = makeError(id, -32601,
                                "Method not found: " + method);
        return true;
    }

private:
    void run() override
    {
        while (! threadShouldExit() && listener != nullptr)
        {
            std::unique_ptr<juce::StreamingSocket> client(
                listener->waitForNextConnection());

            if (client != nullptr && ! threadShouldExit())
                handleClient(*client);
        }
    }

    void sendResponse(juce::StreamingSocket& client, int statusCode,
                      const juce::String& reason,
                      const juce::String& contentType,
                      const juce::String& body,
                      const juce::String& extraHeaders = {})
    {
        const auto bodyUtf8 = body.toRawUTF8();
        const int bodyLength = (int) std::strlen(bodyUtf8);

        juce::String header;
        header << "HTTP/1.1 " << statusCode << " " << reason << "\r\n"
               << "Content-Type: " << contentType << "\r\n"
               << "Content-Length: " << bodyLength << "\r\n"
               << "Connection: close\r\n"
               << "Access-Control-Allow-Origin: *\r\n"
               << "Access-Control-Allow-Headers: content-type, "
                  "mcp-protocol-version\r\n"
               << "Access-Control-Allow-Methods: POST, GET, OPTIONS\r\n"
               << extraHeaders
               << "\r\n";

        const auto headerBytes = header.toRawUTF8();
        const int headerLength = (int) std::strlen(headerBytes);

        if (client.waitUntilReady(false, 2500) <= 0)
            return;

        juce::String full;
        full << header << body;
        const auto fullBytes = full.toRawUTF8();
        const int fullLength = (int) std::strlen(fullBytes);

        int written = 0;

        while (written < fullLength)
        {
            const int n = client.write(fullBytes + written,
                                       fullLength - written);

            if (n <= 0)
                break;

            written += n;
        }

        juce::ignoreUnused(headerLength);
    }

    void handleClient(juce::StreamingSocket& client)
    {
        std::string requestText;
        requestText.reserve(4096);
        char buffer[4096];
        size_t headerEnd = std::string::npos;

        for (int guard = 0; guard < 64 && headerEnd == std::string::npos;
             ++guard)
        {
            if (client.waitUntilReady(true, 2000) <= 0)
                break;

            const int n = client.read(buffer, (int) sizeof(buffer), false);

            if (n <= 0)
                break;

            requestText.append(buffer, (size_t) n);
            headerEnd = requestText.find("\r\n\r\n");

            if (requestText.size() > 262144)
                break;
        }

        if (headerEnd == std::string::npos)
            return;

        const auto headerText = requestText.substr(0, headerEnd);
        const int lineEnd = (int) headerText.find("\r\n");
        const auto requestLine = lineEnd >= 0
                                     ? headerText.substr(0, (size_t) lineEnd)
                                     : headerText;

        std::string method, path;
        {
            const int sp1 = (int) requestLine.find(' ');
            const int sp2 = sp1 >= 0 ? (int) requestLine.find(' ', sp1 + 1)
                                     : -1;

            if (sp1 > 0)
            {
                method = requestLine.substr(0, (size_t) sp1);
                path = sp2 > sp1
                           ? requestLine.substr((size_t) sp1 + 1,
                                                (size_t) (sp2 - sp1 - 1))
                           : requestLine.substr((size_t) sp1 + 1);
            }
        }

        const auto queryPos = path.find('?');

        if (queryPos != std::string::npos)
            path = path.substr(0, queryPos);

        int contentLength = 0;
        {
            std::string lower = headerText;

            for (auto& c : lower)
                c = (char) std::tolower((unsigned char) c);

            const auto pos = lower.find("content-length:");

            if (pos != std::string::npos)
                contentLength =
                    std::atoi(headerText.c_str() + pos + 15);
        }

        if (contentLength < 0)
            contentLength = 0;

        if (contentLength > 2097152)
        {
            sendResponse(client, 413, "Payload Too Large", "application/json",
                         "{\"error\":\"payload too large\"}");
            return;
        }

        std::string body = requestText.substr(headerEnd + 4);

        while ((int) body.size() < contentLength)
        {
            if (client.waitUntilReady(true, 2000) <= 0)
                break;

            const int n = client.read(buffer, (int) sizeof(buffer), false);

            if (n <= 0)
                break;

            body.append(buffer, (size_t) n);
        }

        if ((int) body.size() > contentLength)
            body.resize((size_t) contentLength);

        if (method == "OPTIONS")
        {
            sendResponse(client, 204, "No Content", "text/plain", "");
            return;
        }

        if (method == "GET" && path == "/health")
        {
            sendResponse(client, 200, "OK", "text/plain", "ok");
            return;
        }

        if (path != "/mcp")
        {
            sendResponse(client, 404, "Not Found", "application/json",
                         "{\"error\":\"not found\"}");
            return;
        }

        if (method == "GET")
        {
            sendResponse(client, 405, "Method Not Allowed", "application/json",
                         "{\"error\":\"Streamable HTTP uses POST\"}",
                         "Allow: POST, OPTIONS\r\n");
            return;
        }

        if (method != "POST")
        {
            sendResponse(client, 405, "Method Not Allowed", "application/json",
                         "{\"error\":\"method not allowed\"}",
                         "Allow: POST, OPTIONS\r\n");
            return;
        }

        const auto parsed =
            juce::JSON::parse(juce::String::fromUTF8(body.data(),
                                                     (int) body.size()));

        juce::var response;
        bool hasResponse = false;

        if (parsed.isArray())
        {
            juce::Array<juce::var> responsesArray;

            if (auto* arr = parsed.getArray())
            {
                for (const auto& entry : *arr)
                {
                    juce::var entryResponse;

                    if (processRequest(entry, callbacks, entryResponse))
                        responsesArray.add(entryResponse);
                }
            }

            if (responsesArray.isEmpty())
            {
                sendResponse(client, 202, "Accepted", "application/json", "");
                return;
            }

            response = responsesArray;
            hasResponse = true;
        }
        else if (parsed.isVoid())
        {
            response = makeError(juce::var(), -32700, "Parse error");
            hasResponse = true;
        }
        else
        {
            hasResponse = processRequest(parsed, callbacks, response);
        }

        if (! hasResponse)
        {
            sendResponse(client, 202, "Accepted", "application/json", "");
            return;
        }

        sendResponse(client, 200, "OK", "application/json",
                     juce::JSON::toString(response, false));
    }

    std::unique_ptr<juce::StreamingSocket> listener;
    ServerCallbacks callbacks;
    std::atomic<bool> running { false };
    int actualPort = 0;
};
} // namespace klangmcp
