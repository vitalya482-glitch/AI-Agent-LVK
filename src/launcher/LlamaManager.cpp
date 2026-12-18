#include "launcher/LlamaManager.h"
#include "models/ModelCatalog.h"
#include "port/PortChecker.h"
#include "process/ProcessRunner.h"
#include "util/Text.h"
#include <cctype>
#include <filesystem>
#include <string>

namespace lvk::launcher {
namespace {
std::wstring q(const std::filesystem::path& p) { return util::quote(p.wstring()); }
std::wstring w(const std::string& s) { return util::wide(s); }
std::wstring arg(const std::string& s) { return util::quote(w(s)); }
bool hasToolsRuntime(const std::string& value) {
    std::string normalized;
    normalized.reserve(value.size());
    for (const unsigned char character : value) {
        if (!std::isspace(character)) normalized.push_back(static_cast<char>(std::tolower(character)));
    }
    return !normalized.empty() && normalized != "none" && normalized != "disabled"
        && normalized != "off" && normalized != "false" && normalized != "0" && normalized != "n/a";
}
}

std::wstring LlamaManager::commandLine(const config::Settings& s, const config::Profile& p) const {
    const auto executable=std::filesystem::path(w(s.llamaCommand)).filename().wstring();
    const bool directServer=_wcsicmp(executable.c_str(),L"llama-server.exe")==0||_wcsicmp(executable.c_str(),L"llama-server")==0;
    std::wstring line = std::wstring(directServer?L"-m ":L"serve -m ") + q(p.model)
        + (p.autoFitContext ? std::wstring(L" -c 0 --fit on") : std::wstring(L" -c ") + std::to_wstring(p.context))
        + L" -np " + std::to_wstring(p.parallel)
        + (p.autoFitContext ? std::wstring{} : std::wstring(L" -ngl ") + std::to_wstring(p.gpuLayers))
        + L" -ncmoe " + std::to_wstring(p.cpuMoe)
        + L" --temp " + std::to_wstring(p.temperature)
        + L" --top-k " + std::to_wstring(p.topK)
        + L" --top-p " + std::to_wstring(p.topP)
        + L" --presence-penalty " + std::to_wstring(p.presencePenalty)
        + L" --repeat-penalty " + std::to_wstring(p.repeatPenalty)
        + L" --frequency-penalty " + std::to_wstring(p.frequencyPenalty)
        + L" --batch-size " + std::to_wstring(p.batchSize)
        + L" --ubatch-size " + std::to_wstring(p.ubatchSize)
        + L" -ctk " + arg(p.kvK)
        + L" -ctv " + arg(p.kvV)
        + L" --flash-attn " + arg(p.flashAttention);

    if (!p.visionProjector.empty())
        line += L" --mmproj " + q(p.visionProjector) + L" --no-mmproj-offload";
    if (p.reasoningBudget >= 0)
        line += L" --reasoning-budget " + std::to_wstring(p.reasoningBudget);
    if (p.lazyMode == "off" || p.lazyMode == "on")
        line += L" --lazy-mode " + w(p.lazyMode);
    if (p.loadMode == "none") line += L" --load-mode none";

    // Never request MTP from a profile that is not explicitly marked as MTP-capable.
    if (p.mtpSupported && p.mtpFileAvailable && !p.mtpModelPath.empty() && p.specType != "none") {
        line += L" --model-draft " + q(p.mtpModelPath) + L" --spec-type " + arg(p.specType)
            + L" --spec-draft-n-max " + std::to_wstring(p.specDraftNMax);
    }

    line += L" --tools " + arg(p.tools);
    if (hasToolsRuntime(p.toolsRuntime)) line += L" --tools-runtime " + arg(p.toolsRuntime);
    line += L" --metrics";
    line += L" --host " + arg(s.host)
        + L" --port " + std::to_wstring(s.port);
    if (p.agentTurnLimit != 0) {
        const auto limit = p.agentTurnLimit < 0 ? std::string("\"Infinity\"") : std::to_string(p.agentTurnLimit);
        line += L" --ui-config " + arg(std::string("{\"agenticMaxTurns\":") + limit + "}");
    }
    return line;
}

bool LlamaManager::start(const config::Settings& s, const config::Profile& p, std::string& e) {
    if (running()) { e = "llama server is already running."; return false; }
    std::error_code ec;
    if (!models::modelFilesPresent(p.model)) { e = "Model file or GGUF shard missing: "+util::pathText(p.model); return false; }
    if (!p.visionProjector.empty() && (!p.visionProjector.is_absolute() ||
        !std::filesystem::is_regular_file(p.visionProjector,ec))) {
        e = "Vision projector missing or path not absolute: " + util::pathText(p.visionProjector);
        return false;
    }
    const auto exe=process::findOnPath(w(s.llamaCommand));
    if(exe.empty()){e="llama executable not found: "+s.llamaCommand;return false;}
    auto checked=p;checked.mtpFileAvailable=!p.mtpModelPath.empty()&&std::filesystem::is_regular_file(p.mtpModelPath,ec);
    log_.write("Starting: "+util::utf8(util::quote(exe.wstring())+L" "+commandLine(s,checked)));
    if (!process_.start(exe.wstring(), commandLine(s, checked), {}, [this](const std::string& x) { log_.write(x); })) {
        e = "Could not start llama serve. Check llama_command and its permissions.";
        return false;
    }
    return true;
}
bool LlamaManager::stop() { return process_.stop(); }
bool LlamaManager::running() const { return process_.running(); }
}
