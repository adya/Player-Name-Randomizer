#include "Hotkeys.h"
#include "LookupNameDefinitions.h"
#include "Menu.h"
#include "VR Support/MockKeyboard.h"
#include "VR Support/NameInput.h"
#include "Options.h"
#include "Papyrus.h"

// ReSharper disable once CppParameterMayBeConstPtrOrRef
void MessageHandler(SKSE::MessagingInterface::Message* a_message) {
	switch (a_message->type) {
	case SKSE::MessagingInterface::kPostLoad:
		PNR::LoadNameDefinitions();
		break;
	case SKSE::MessagingInterface::kDataLoaded:
		PNR::Options::Load();
		logger::info("{:*^30}", "EVENTS");
		PNR::Hotkeys::Manager::Register();
		PNR::Menu::Register();
#ifndef NDEBUG
		if (!REL::Module::IsVR()) {
			PNR::MockKeyboard::Register();
		}
#endif
		break;
	default:
		break;
	}
}

SKSE_EXPORT constinit auto SKSEPlugin_Version = []() {
	SKSE::PluginVersionData v;
	v.PluginVersion(Version::MAJOR);
	v.PluginName("PlayerNameRandomizer");
	v.AuthorName("sasnikol");
	v.UsesAddressLibrary();
	v.UsesUpdatedStructs();
	v.CompatibleVersions({ SKSE::RUNTIME_SSE_LATEST });

	return v;
}();

SKSE_EXPORT bool SKSEPlugin_Query(const SKSE::QueryInterface* a_skse, SKSE::PluginInfo* a_info) {
	a_info->infoVersion = SKSE::PluginInfo::kVersion;
	a_info->name = SKSEPlugin_Version.pluginName;
	a_info->version = SKSEPlugin_Version.pluginVersion;

	if (a_skse->IsEditor()) {
		logger::critical("Loaded in editor, marking as incompatible"sv);
		return false;
	}

	const auto ver = a_skse->RuntimeVersion();
	if (ver < (REL::Module::IsVR() ? SKSE::RUNTIME_VR_1_4_15 : SKSE::RUNTIME_SSE_1_5_39)) {
		logger::critical("Unsupported runtime version {}", ver.string());
		return false;
	}

	return true;
}

void InitializeLog() {
	auto path = logger::log_directory();
	if (!path) {
		stl::report_and_fail("Failed to find standard logging directory"sv);
	}

	*path /= fmt::format(FMT_STRING("{}.log"), Version::PROJECT);
	auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(path->string(), true);

	auto log = std::make_shared<spdlog::logger>("global log"s, std::move(sink));

	log->set_level(spdlog::level::info);
	log->flush_on(spdlog::level::info);

	spdlog::set_default_logger(std::move(log));
	spdlog::set_pattern("[%H:%M:%S] %v"s);

	logger::info(FMT_STRING("{} v{}"), Version::PROJECT, Version::NAME);
}

SKSE_EXPORT bool SKSEPlugin_Load(const SKSE::LoadInterface* a_skse) {
	InitializeLog();

	logger::info("Game version : {}", a_skse->RuntimeVersion().string());

	SKSE::Init(a_skse, { .log = false });

	PNR::NameInput::Install();

	SKSE::GetMessagingInterface()->RegisterListener(MessageHandler);
	SKSE::GetPapyrusInterface()->Register(PNR::Papyrus::Register);

	return true;
}
