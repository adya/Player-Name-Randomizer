#include "LookupNameDefinitions.h"
#include "CLIBUtil/distribution.hpp"
#include "NameDefinitionDecoder.h"

namespace PNR
{
	void LogNamesVariant(std::string_view name, const NameDefinition::NamesVariant& variant, bool useCircumfix) {
		if (const auto size = variant.names.size(); size > 0) {
			logger::info("\t\t{}: {}", name, size);
			const auto prefix = variant.prefix.names.size();
			const auto suffix = variant.suffix.names.size();
			if (useCircumfix) {
				const auto circumfix = std::min(prefix, suffix);
				if (circumfix > 0) {
					const auto trimmedPrefixes = prefix - circumfix;
					const auto trimmedSuffixes = suffix - circumfix;
					logger::info("\t\t\tCircumfix: {}", circumfix);
					if (trimmedPrefixes > 0) {
						logger::warn("\t\t\tWARN: {} last prefixes will be ignored", trimmedPrefixes);
					} else if (trimmedSuffixes > 0) {
						logger::warn("\t\t\tWARN: {} last suffixes will be ignored", trimmedSuffixes);
					}
				}
			} else {
				if (prefix > 0) {
					logger::info("\t\t\tPrefix: {}", prefix);
				}
				if (suffix > 0) {
					logger::info("\t\t\tSuffix: {}", suffix);
				}
			}
		}
	}

	void LogNameSegment(std::string_view name, const NameDefinition::NameSegment& namePart) {
		const auto inherits = namePart.shouldInherit;

		if (!inherits && namePart.IsEmpty())
			return;

		logger::info("\t{} Names:", name);
		if (inherits) {
			logger::info("\t\tInherits from the next Name Definition");
			if (namePart.IsStatic() && !namePart.IsEmpty()) {
				logger::warn("\t\tWARN: Redundant inheritance, since {} Name will always be produced by this Name Definition", name);
			}
		}

		LogNamesVariant("Male"sv, namePart.male, namePart.useCircumfix);
		LogNamesVariant("Female"sv, namePart.female, namePart.useCircumfix);
		LogNamesVariant("Any"sv, namePart.any, namePart.useCircumfix);
	}

	void LogDefinition(const NameDefinition& definition) {
		std::vector<std::string> scopes{};
		if (has(definition.scope, NameDefinition::Scope::kName)) {
			scopes.emplace_back("Names");
		}
		if (has(definition.scope, NameDefinition::Scope::kTitle)) {
			scopes.emplace_back("Titles");
		}
		if (has(definition.scope, NameDefinition::Scope::kObscurity)) {
			scopes.emplace_back("Obscurity");
		}

		if (!definition.HasDefaultScopes()) {
			logger::info("\tUsed for {}", clib_util::string::join(scopes, " and "));
		}

		LogNameSegment("First"sv, definition.firstName);
		LogNameSegment("Last"sv, definition.lastName);
	}

	bool LoadNameDefinitions() {
		logger::info("{:*^30}", "NAME DEFINITIONS");
		constexpr auto folder = R"(Data\SKSE\Plugins\NPCsNamesDistributor)";

		try {
			const auto files = clib_util::distribution::get_configs_paths(folder, ""sv, ".json"sv);

			if (files.empty()) {
				logger::info("No Name Definition files found. Player Name Randomizer will not be able to pick names.");
				logger::info("Make sure your Name Definition files are located at {}", folder);
				return false;
			}
			logger::info("{} Name Definition files found", files.size());
			int                   validFiles = 0;
			NameDefinitionDecoder decoder{};
			for (const auto& file : files) {
				std::string name;
				try {
					// Throws when the name can't be represented in the system's code page.
					name = file.stem().string();
					logger::info("Loading \"{}\"", name);
					auto definition = decoder.decode(file);
					definition.name = name;
					if (has(definition.scope, NameDefinition::Scope::kName)) {
						loadedDefinitions[name] = definition;
					} else {
						logger::info("Name Definition '{}' will be ignored as it doesn't have 'Name' scope", name);
					}
					LogDefinition(definition);
					++validFiles;
				} catch (const std::exception& error) {
					logger::critical("\tFailed to decode Name Definition {} with error: {} ", name, error.what());
				}
			}
			return validFiles > 0;
		} catch (const std::exception& error) {
			logger::critical("Failed to load Name Definitions from {} with error: {}", folder, error.what());
			return false;
		}
	}
}
