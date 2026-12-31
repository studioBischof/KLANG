#include "KlangMcp.h"

#include "PluginProcessor.h"
#include "core/ModelCatalog.h"

#include "McpParameterTools.h"

#include <chrono>
#include <thread>

namespace
{
juce::File klangMcpGuiStateFile()
{
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
        .getChildFile("KLANG")
        .getChildFile("ui")
        .getChildFile("gui-state.json");
}

juce::File klangPresetFolder()
{
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
        .getChildFile("KLANG")
        .getChildFile("Presets");
}

klangmcp::Tool makeTool(const char* name, const char* description,
                        juce::var schema)
{
    return klangmcp::Tool { name, description, std::move(schema) };
}

juce::String relativePathFrom(const juce::File& root, const juce::File& file)
{
    if (file == root)
        return {};

    if (! file.isAChildOf(root))
        return file.getFullPathName();

    return file.getRelativePathFrom(root).replaceCharacter('\\', '/');
}

juce::ValueTree parsePresetFile(const juce::File& file)
{
    if (! file.existsAsFile())
        return {};

    auto xml = juce::XmlDocument::parse(file);

    if (xml == nullptr)
        return {};

    auto state = juce::ValueTree::fromXml(*xml);

    if (! state.isValid())
        return {};

    // Keep the preset's tutorial link/description, but never let an old
    // preset carry editor-only global properties into the live state.
    state.removeProperty("theme", nullptr);
    state.removeProperty("numbersMode", nullptr);
    state.removeProperty("animationMode", nullptr);
    state.removeProperty("filterAnim", nullptr);
    state.removeProperty("envAnim", nullptr);
    state.removeProperty("filterEnvAnim", nullptr);
    state.removeProperty("auxEnvAnim", nullptr);
    state.removeProperty("ampEnvAnim", nullptr);
    state.removeProperty("seqPanel", nullptr);
    state.removeProperty("settingsOpen", nullptr);
    state.removeProperty("masterFxOpen", nullptr);
    state.removeProperty("auxOscSliderMode", nullptr);
    state.removeProperty("noiseSliderView", nullptr);
    return state;
}
} // namespace

KlangMcp::KlangMcp(MacroSixAudioProcessor& processorIn)
    : processor(processorIn)
{
}

KlangMcp::~KlangMcp()
{
    server.stop();
}

bool KlangMcp::readEnabledFromGuiState()
{
    const auto file = klangMcpGuiStateFile();

    if (! file.existsAsFile())
        return false;

    const auto parsed = juce::JSON::parse(file.loadFileAsString());

    if (auto* obj = parsed.getDynamicObject())
        return (bool) obj->getProperty("mcpEnabled");

    return false;
}

void KlangMcp::writeEnabledToGuiState(bool enabled)
{
    const auto file = klangMcpGuiStateFile();
    auto* root = new juce::DynamicObject();

    if (file.existsAsFile())
        if (const auto parsed =
                juce::JSON::parse(file.loadFileAsString());
            parsed.getDynamicObject() != nullptr)
            for (const auto& prop : parsed.getDynamicObject()->getProperties())
                root->setProperty(prop.name, prop.value);

    root->setProperty("mcpEnabled", enabled);
    file.getParentDirectory().createDirectory();
    file.replaceWithText(juce::JSON::toString(juce::var(root), true));
}

bool KlangMcp::setEnabled(bool enabled)
{
    if (! enabled)
    {
        server.stop();
        lastError.clear();
        writeEnabledToGuiState(false);
        return true;
    }

    if (server.isRunning())
        return true;

    klangmcp::ServerCallbacks callbacks;
    callbacks.serverName = "KLANG";
    callbacks.serverVersion = POLY_VERSION_STRING;
    callbacks.listTools = [this] { return buildTools(); };
    callbacks.callTool = [this](const juce::String& name,
                                const juce::var& arguments)
    {
        return callTool(name, arguments);
    };

    if (! server.start(kDefaultPort, std::move(callbacks)))
    {
        lastError = "Port " + juce::String(kDefaultPort)
                    + " is already in use";
        return false;
    }

    lastError.clear();
    writeEnabledToGuiState(true);
    return true;
}

juce::String KlangMcp::getStatusText() const
{
    if (server.isRunning())
        return server.getUrl();

    if (lastError.isNotEmpty())
        return lastError;

    return "http://127.0.0.1:" + juce::String(kDefaultPort) + "/mcp";
}

klangmcp::ToolResult KlangMcp::handleToolForTests(
    const juce::String& name, const juce::var& arguments)
{
    return callToolOnMessageThread(name, arguments);
}

std::vector<klangmcp::Tool> KlangMcp::buildTools() const
{
    using namespace klangmcp;
    std::vector<Tool> tools;

    tools.push_back(makeTool(
        "get_info",
        "Return KLANG status: current preset, model, sample rate, output peak "
        "and the MCP endpoint.",
        schemaObject({})));

    tools.push_back(makeTool(
        "list_parameters",
        "List KLANG parameters with id, name, value, range and choices. "
        "Optional filter matches id/name substrings.",
        schemaObject({
            { "filter", schemaString("Optional id/name substring filter") },
            { "includeChoices", schemaBool("Include choice names (default true)") }
        })));

    tools.push_back(makeTool(
        "get_parameter",
        "Return one parameter's current value and metadata.",
        schemaObject({ { "id", schemaString("Parameter id") } }, { "id" })));

    tools.push_back(makeTool(
        "set_parameter",
        "Set one parameter by id. Choice parameters accept the choice name or "
        "index, bools accept true/false, floats accept actual values.",
        schemaObject({
            { "id", schemaString("Parameter id") },
            { "value", schemaString("Value (number, choice name, or true/false)") }
        }, { "id", "value" })));

    tools.push_back(makeTool(
        "set_parameters",
        "Set multiple parameters in one call. \"parameters\" is an array of "
        "{id,value} or an object mapping ids to values.",
        schemaObject({
            { "parameters", schemaAnyObject("Array or object of id/value pairs") }
        }, { "parameters" })));

    tools.push_back(makeTool(
        "list_models",
        "List all Braids and Plaits oscillator models with index, stable id, "
        "family and description.",
        schemaObject({})));

    tools.push_back(makeTool(
        "set_model",
        "Select an oscillator model by stableId, name or catalog index.",
        schemaObject({
            { "modelId", schemaString("Stable model id, e.g. plaits/chords") },
            { "name", schemaString("Model name, e.g. CSAW") },
            { "index", schemaNumber("Catalog index 0..107") }
        })));

    tools.push_back(makeTool(
        "list_presets",
        "List XML presets in Documents/KLANG/Presets (name, relative path, "
        "folder, description, tutorial).",
        schemaObject({
            { "filter", schemaString("Optional name/path substring filter") }
        })));

    tools.push_back(makeTool(
        "load_preset",
        "Load a preset by relative path (e.g. Braids/Rings.xml) or by name.",
        schemaObject({
            { "path", schemaString("Relative path under Presets/") },
            { "name", schemaString("Preset file stem, e.g. Rings or Init") }
        })));

    tools.push_back(makeTool(
        "save_preset",
        "Save the current KLANG state as a user preset XML. Defaults to the "
        "Presets root; Tutorial is reserved and rejected.",
        schemaObject({
            { "name", schemaString("Preset name") },
            { "folder", schemaString("Optional relative folder under Presets/") },
            { "description", schemaString("Optional preset description") },
            { "overwrite", schemaBool("Overwrite an existing file (default false)") }
        }, { "name" })));

    tools.push_back(makeTool(
        "get_multi_targets",
        "Return the Multi modulation target lists. A matrix slot whose "
        "destination is Multi fans its source out to up to 16 targets, each "
        "with its own amount (-100..100). Optional slot (1..10) limits the "
        "result to one matrix slot.",
        schemaObject({
            { "slot", schemaNumber("Optional matrix slot 1..10") }
        })));

    tools.push_back(makeTool(
        "set_multi_target",
        "Add or update one target of a Multi modulation slot. dest is the "
        "matrix destination name (e.g. 'Filter/Cutoff', 'Cutoff' or "
        "'Tape/Drive') or the stable destination id. amount is -100..100.",
        schemaObject({
            { "slot", schemaNumber("Matrix slot 1..10") },
            { "dest", schemaString("Destination name or stable id") },
            { "amount", schemaNumber("Depth -100..100") }
        }, { "slot", "dest", "amount" })));

    tools.push_back(makeTool(
        "remove_multi_target",
        "Remove one target from a Multi modulation slot.",
        schemaObject({
            { "slot", schemaNumber("Matrix slot 1..10") },
            { "dest", schemaString("Destination name or stable id") }
        }, { "slot", "dest" })));

    tools.push_back(makeTool(
        "clear_multi_targets",
        "Remove all targets from a Multi modulation slot.",
        schemaObject({
            { "slot", schemaNumber("Matrix slot 1..10") }
        }, { "slot" })));

    tools.push_back(makeTool(
        "note_on",
        "Send a MIDI note-on to KLANG (channel 1..16, note 0..127, velocity 1..127).",
        schemaObject({
            { "note", schemaNumber("MIDI note 0..127") },
            { "velocity", schemaNumber("Velocity 1..127 (default 100)") },
            { "channel", schemaNumber("MIDI channel 1..16 (default 1)") }
        }, { "note" })));

    tools.push_back(makeTool(
        "note_off",
        "Send a MIDI note-off to KLANG.",
        schemaObject({
            { "note", schemaNumber("MIDI note 0..127") },
            { "channel", schemaNumber("MIDI channel 1..16 (default 1)") }
        }, { "note" })));

    tools.push_back(makeTool(
        "all_notes_off",
        "Release all notes and kill latched notes.",
        schemaObject({})));

    return tools;
}

klangmcp::ToolResult KlangMcp::callTool(const juce::String& name,
                                        const juce::var& arguments)
{
    klangmcp::ToolResult result;

    if (! klangmcp::dispatchToMessageThread(
            [this, name, arguments, &result]
            {
                result = callToolOnMessageThread(name, arguments);
            }))
        return klangmcp::ToolResult::error(
            "Message thread timeout while handling " + name);

    return result;
}

klangmcp::ToolResult KlangMcp::callToolOnMessageThread(
    const juce::String& name, const juce::var& arguments)
{
    using namespace klangmcp;
    auto& apvts = processor.apvts;
    auto* args = arguments.getDynamicObject();

    if (name == "get_info")
    {
        auto* obj = new juce::DynamicObject();
        obj->setProperty("product", "KLANG");
        obj->setProperty("version", POLY_VERSION_STRING);
        obj->setProperty("preset",
                         apvts.state.getProperty("preset", "").toString());
        obj->setProperty("description",
                         apvts.state.getProperty("description", "").toString());
        obj->setProperty("sampleRate", processor.getScopeSampleRate());
        obj->setProperty("outputPeak", (double) processor.peekOutputPeak());
        obj->setProperty("mcpEnabled", isEnabled());
        obj->setProperty("mcpUrl", getStatusText());
        obj->setProperty("parameterCount",
                         (int) apvts.processor.getParameters().size());

        if (auto* shapeParam = findParameter(apvts, "shape"))
        {
            const int modelIndex = modelcatalog::clampIndex(
                juce::roundToInt(actualParameterValue(*shapeParam)));
            const auto& model = modelcatalog::at(modelIndex);
            auto* modelObj = new juce::DynamicObject();
            modelObj->setProperty("index", modelIndex);
            modelObj->setProperty(
                "name", juce::String::fromUTF8(model.name != nullptr
                                                   ? model.name : ""));
            modelObj->setProperty(
                "family", juce::String::fromUTF8(
                              modelcatalog::familyName(model.family)));
            modelObj->setProperty(
                "stableId", juce::String::fromUTF8(
                                model.stableId != nullptr ? model.stableId : ""));
            modelObj->setProperty(
                "description",
                juce::String::fromUTF8(model.description != nullptr
                                           ? model.description : ""));
            obj->setProperty("model", juce::var(modelObj));
        }

        return ToolResult::okJson(juce::var(obj));
    }

    if (name == "list_parameters")
    {
        const auto filter = args != nullptr
                                ? args->getProperty("filter").toString()
                                : juce::String();
        const bool includeChoices =
            args == nullptr
                ? true
                : (args->hasProperty("includeChoices")
                       ? (bool) args->getProperty("includeChoices")
                       : true);
        auto* obj = new juce::DynamicObject();
        obj->setProperty("parameters",
                         allParametersInfo(apvts, filter, includeChoices));
        return ToolResult::okJson(juce::var(obj));
    }

    if (name == "get_parameter")
    {
        const auto id = args != nullptr
                            ? args->getProperty("id").toString()
                            : juce::String();

        if (auto* param = findParameter(apvts, id))
            return ToolResult::okJson(parameterInfo(*param, true));

        return ToolResult::error("Unknown parameter: " + id);
    }

    if (name == "set_parameter")
    {
        const auto id = args != nullptr
                            ? args->getProperty("id").toString()
                            : juce::String();

        if (id.isEmpty())
            return ToolResult::error("Missing parameter id");

        const auto value = args->getProperty("value");
        const auto result = setParametersResult(apvts, id, value);
        apvts.copyState();

        if (! (bool) result["ok"])
            return ToolResult::error(result["error"].toString());

        return ToolResult::okJson(result);
    }

    if (name == "set_parameters")
    {
        auto result = applyParameterBatch(apvts, arguments);

        if (! result.isError)
            apvts.copyState();

        return result;
    }

    if (name == "get_multi_targets" || name == "set_multi_target"
        || name == "remove_multi_target" || name == "clear_multi_targets")
    {
        const auto slotArg = args != nullptr ? args->getProperty("slot") : juce::var();
        const int slotOneBased = slotArg.isVoid() ? 0 : (int) slotArg;
        const int slot = slotOneBased - 1;
        const bool slotGiven = ! slotArg.isVoid();

        if (slotGiven && (slot < 0 || slot >= MacroSixAudioProcessor::kMultiSlotCount))
            return ToolResult::error("slot must be 1..10");

        auto resolveDest = [this](const juce::var& v) -> int
        {
            if (v.isInt() || v.isInt64() || v.isDouble())
                return (int) v;

            const auto text = v.toString().trim();

            if (text.isEmpty())
                return 0;

            if (text.containsOnly("0123456789"))
                return text.getIntValue();

            return modDestIdForName(text);
        };

        if (name == "set_multi_target")
        {
            if (! slotGiven)
                return ToolResult::error("Missing slot (1..10)");

            const int destId = resolveDest(args->getProperty("dest"));

            if (destId <= 0)
                return ToolResult::error("Unknown destination");

            const double amount = (double) args->getProperty("amount");

            if (! processor.addOrUpdateMultiTarget(slot, destId, (float) amount))
                return ToolResult::error(
                    "Could not store target (slot full or destination invalid)");
        }
        else if (name == "remove_multi_target")
        {
            if (! slotGiven)
                return ToolResult::error("Missing slot (1..10)");

            const int destId = resolveDest(args->getProperty("dest"));

            if (destId <= 0)
                return ToolResult::error("Unknown destination");

            processor.removeMultiTarget(slot, destId);
        }
        else if (name == "clear_multi_targets")
        {
            if (! slotGiven)
                return ToolResult::error("Missing slot (1..10)");

            processor.clearMultiSlot(slot);
        }

        auto* out = new juce::DynamicObject();
        juce::Array<juce::var> slots;

        for (int s = 0; s < MacroSixAudioProcessor::kMultiSlotCount; ++s)
        {
            if (slotGiven && s != slot)
                continue;

            MacroSixAudioProcessor::MultiSlot data;
            processor.getMultiSlot(s, data);

            if (slotGiven && name == "get_multi_targets" && data.count == 0)
            {
                // still report the requested slot with an empty target list
            }

            auto* slotObj = new juce::DynamicObject();
            slotObj->setProperty("slot", s + 1);
            juce::Array<juce::var> targets;

            for (int t = 0; t < data.count; ++t)
            {
                auto* targetObj = new juce::DynamicObject();
                targetObj->setProperty("destId", data.targets[(size_t) t].dest);
                targetObj->setProperty(
                    "dest", modDestShortLabel(data.targets[(size_t) t].dest));
                targetObj->setProperty("amount",
                                       data.targets[(size_t) t].amount);
                targets.add(juce::var(targetObj));
            }

            slotObj->setProperty("targets", targets);
            slots.add(juce::var(slotObj));
        }

        out->setProperty("slots", slots);
        return ToolResult::okJson(juce::var(out));
    }

    if (name == "list_models")
    {
        juce::Array<juce::var> models;

        for (int i = 0; i < modelcatalog::count; ++i)
        {
            const auto& model = modelcatalog::at(i);
            auto* obj = new juce::DynamicObject();
            obj->setProperty("index", i);
            obj->setProperty(
                "name", juce::String::fromUTF8(model.name != nullptr
                                                   ? model.name : ""));
            obj->setProperty(
                "stableId", juce::String::fromUTF8(
                                model.stableId != nullptr ? model.stableId : ""));
            obj->setProperty(
                "family", juce::String::fromUTF8(
                              modelcatalog::familyName(model.family)));
            obj->setProperty(
                "group", juce::String::fromUTF8(model.group != nullptr
                                                    ? model.group : ""));
            obj->setProperty(
                "description",
                juce::String::fromUTF8(model.description != nullptr
                                           ? model.description : ""));
            obj->setProperty("nativeStereo",
                             modelcatalog::isNativeStereoModel(i));
            obj->setProperty("trimDb",
                             (double) modelcatalog::modelTrimDb(i));
            models.add(juce::var(obj));
        }

        auto* out = new juce::DynamicObject();
        out->setProperty("models", models);
        return ToolResult::okJson(juce::var(out));
    }

    if (name == "set_model")
    {
        int index = -1;

        if (args != nullptr)
        {
            const auto modelId = args->getProperty("modelId").toString();
            const auto modelName = args->getProperty("name").toString();
            const auto indexVar = args->getProperty("index");

            if (modelId.isNotEmpty())
                index = modelcatalog::indexOfStableId(modelId.toRawUTF8());

            if (index < 0 && modelName.isNotEmpty())
                for (int i = 0; i < modelcatalog::count; ++i)
                    if (juce::String::fromUTF8(
                            modelcatalog::at(i).name != nullptr
                                ? modelcatalog::at(i).name
                                : "")
                            .equalsIgnoreCase(modelName))
                    {
                        index = i;
                        break;
                    }

            if (index < 0 && ! indexVar.isVoid())
                index = (int) indexVar;
        }

        if (index < 0 || index >= modelcatalog::count)
            return ToolResult::error(
                "Unknown model; pass modelId, name or index (0..107)");

        auto* shape = findParameter(apvts, "shape");

        if (shape == nullptr)
            return ToolResult::error("shape parameter not found");

        juce::String error;

        if (! setParameterValue(*shape, juce::var(index), error))
            return ToolResult::error(error);

        apvts.copyState();
        const auto& model = modelcatalog::at(index);
        auto* obj = new juce::DynamicObject();
        obj->setProperty("index", index);
        obj->setProperty(
            "name", juce::String::fromUTF8(model.name != nullptr
                                               ? model.name : ""));
        obj->setProperty(
            "stableId", juce::String::fromUTF8(
                            model.stableId != nullptr ? model.stableId : ""));
        return ToolResult::okJson(juce::var(obj));
    }

    if (name == "list_presets")
    {
        const auto root = klangPresetFolder();
        const auto filter = args != nullptr
                                ? args->getProperty("filter")
                                      .toString()
                                      .trim()
                                      .toLowerCase()
                                : juce::String();
        juce::Array<juce::var> presets;

        if (root.isDirectory())
        {
            auto files = root.findChildFiles(juce::File::findFiles, true,
                                             "*.xml");
            files.sort();

            for (const auto& file : files)
            {
                const auto rel = relativePathFrom(root, file);
                const auto stem = file.getFileNameWithoutExtension();

                if (filter.isNotEmpty()
                    && ! rel.toLowerCase().contains(filter)
                    && ! stem.toLowerCase().contains(filter))
                    continue;

                auto* obj = new juce::DynamicObject();
                obj->setProperty("name", stem);
                obj->setProperty("path", rel);
                const auto folder = file.getParentDirectory() == root
                                        ? juce::String()
                                        : relativePathFrom(
                                              root,
                                              file.getParentDirectory());
                obj->setProperty("folder", folder);

                if (auto xml = juce::XmlDocument::parse(file))
                {
                    obj->setProperty(
                        "description",
                        xml->getStringAttribute("description").trim());
                    obj->setProperty(
                        "tutorial", xml->getStringAttribute("tutorial").trim());
                }

                presets.add(juce::var(obj));
            }
        }

        auto* out = new juce::DynamicObject();
        out->setProperty("root", root.getFullPathName());
        out->setProperty("presets", presets);
        return ToolResult::okJson(juce::var(out));
    }

    if (name == "load_preset")
    {
        const auto root = klangPresetFolder();
        const auto relArg = args != nullptr
                                ? args->getProperty("path").toString().trim()
                                : juce::String();
        const auto nameArg = args != nullptr
                                 ? args->getProperty("name").toString().trim()
                                 : juce::String();

        juce::File target;

        if (relArg.isNotEmpty())
        {
            target = root.getChildFile(relArg);

            if (! target.existsAsFile() && ! relArg.endsWithIgnoreCase(".xml"))
                target = root.getChildFile(relArg + ".xml");
        }
        else if (nameArg.isNotEmpty())
        {
            const auto wanted = nameArg.toLowerCase();

            if (auto files = root.findChildFiles(juce::File::findFiles, true,
                                                  "*.xml");
                ! files.isEmpty())
            {
                files.sort();

                for (const auto& file : files)
                {
                    const auto rel = relativePathFrom(root, file);

                    if (rel.equalsIgnoreCase(nameArg)
                        || file.getFileName().equalsIgnoreCase(nameArg)
                        || file.getFileNameWithoutExtension()
                               .equalsIgnoreCase(nameArg))
                    {
                        target = file;
                        break;
                    }

                    if (rel.toLowerCase().endsWith("/" + wanted)
                        || rel.toLowerCase().endsWith("/" + wanted + ".xml"))
                    {
                        target = file;
                        break;
                    }
                }
            }
        }

        if (! target.existsAsFile()
            || (target != root && ! target.isAChildOf(root)))
            return ToolResult::error("Preset not found");

        auto state = parsePresetFile(target);

        if (! state.isValid())
            return ToolResult::error("Preset XML could not be read");

        const auto rel = relativePathFrom(root, target);
        processor.beginPresetFadeOut();
        std::this_thread::sleep_for(std::chrono::milliseconds(45));
        processor.loadPresetState(state, rel,
                                  "Load Preset "
                                      + target.getFileNameWithoutExtension());
        processor.endPresetFadeOut();

        auto* obj = new juce::DynamicObject();
        obj->setProperty("loaded", true);
        obj->setProperty("path", rel);
        obj->setProperty("preset",
                         apvts.state.getProperty("preset", "").toString());
        return ToolResult::okJson(juce::var(obj));
    }

    if (name == "save_preset")
    {
        const auto nameArg = args != nullptr
                                 ? args->getProperty("name").toString().trim()
                                 : juce::String();

        if (nameArg.isEmpty())
            return ToolResult::error("Missing preset name");

        const auto folderArg = args != nullptr
                                   ? args->getProperty("folder").toString().trim()
                                   : juce::String();
        const auto description = args != nullptr
                                     ? args->getProperty("description")
                                           .toString()
                                           .trim()
                                     : juce::String();
        const bool overwrite =
            args != nullptr && (bool) args->getProperty("overwrite");

        auto folder = klangPresetFolder();

        if (folderArg.isNotEmpty())
        {
            auto parts = juce::StringArray::fromTokens(folderArg, "/\\", "");
            parts.removeEmptyStrings();

            for (const auto& part : parts)
            {
                if (part.equalsIgnoreCase("Tutorial"))
                    return ToolResult::error(
                        "Presets cannot be saved in the Tutorial folder");

                if (part.containsAnyOf("/\\:*?\"<>|"))
                    return ToolResult::error("Invalid preset folder name");

                folder = folder.getChildFile(part);
            }
        }

        auto stem = juce::File::createLegalFileName(nameArg).trim();
        stem = stem.replaceCharacter('.', '_');

        if (stem.isEmpty())
            return ToolResult::error("Invalid preset name");

        folder.createDirectory();
        const auto file = folder.getChildFile(stem + ".xml");

        if (file.existsAsFile() && ! overwrite)
            return ToolResult::error(
                "Preset already exists (set overwrite=true to replace): "
                + relativePathFrom(klangPresetFolder(), file));

        const auto rel = relativePathFrom(klangPresetFolder(), file);
        auto state = apvts.copyState();
        state.setProperty("preset", rel, nullptr);

        if (description.isNotEmpty())
            state.setProperty("description", description, nullptr);
        else
            state.removeProperty("description", nullptr);

        state.removeProperty("theme", nullptr);
        state.removeProperty("settingsOpen", nullptr);
        state.removeProperty("masterFxOpen", nullptr);
        state.removeProperty("numbersMode", nullptr);
        state.removeProperty("animationMode", nullptr);

        auto xml = state.createXml();

        if (xml == nullptr || ! xml->writeTo(file))
            return ToolResult::error("Could not write preset file");

        auto* obj = new juce::DynamicObject();
        obj->setProperty("saved", true);
        obj->setProperty("path", rel);
        obj->setProperty("file", file.getFullPathName());
        return ToolResult::okJson(juce::var(obj));
    }

    if (name == "note_on" || name == "note_off")
    {
        int note = 60;
        int velocity = 100;
        int channel = 1;

        if (args != nullptr)
        {
            note = (int) args->getProperty("note");
            velocity = args->hasProperty("velocity")
                           ? (int) args->getProperty("velocity")
                           : 100;
            channel = args->hasProperty("channel")
                          ? (int) args->getProperty("channel")
                          : 1;
        }

        if (note < 0 || note > 127)
            return ToolResult::error("note must be 0..127");

        channel = juce::jlimit(1, 16, channel);

        if (name == "note_on")
        {
            velocity = juce::jlimit(1, 127, velocity);
            processor.injectMcpMidiMessage(
                juce::MidiMessage::noteOn(channel, note,
                                          (juce::uint8) velocity));
        }
        else
        {
            processor.injectMcpMidiMessage(
                juce::MidiMessage::noteOff(channel, note));
        }

        auto* obj = new juce::DynamicObject();
        obj->setProperty("sent", true);
        obj->setProperty("note", note);
        obj->setProperty("channel", channel);

        if (name == "note_on")
            obj->setProperty("velocity", velocity);

        return ToolResult::okJson(juce::var(obj));
    }

    if (name == "all_notes_off")
    {
        for (int channel = 1; channel <= 16; ++channel)
            processor.injectMcpMidiMessage(
                juce::MidiMessage::allNotesOff(channel));

        processor.killLatchedNotes();

        auto* obj = new juce::DynamicObject();
        obj->setProperty("ok", true);
        return ToolResult::okJson(juce::var(obj));
    }

    return ToolResult::error("Unknown tool: " + name);
}
