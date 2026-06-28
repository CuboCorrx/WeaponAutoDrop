#include <RE/Skyrim.h>
#include <SKSE/SKSE.h>
#include <SKSE/Logger.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <cstring>

using namespace SKSE;
using namespace RE;

class WeaponDropHandler : public BSTEventSink<TESContainerChangedEvent>
{
public:
    BSEventNotifyControl ProcessEvent(const TESContainerChangedEvent* event, BSTEventSource<TESContainerChangedEvent>*) override
    {
        auto player = PlayerCharacter::GetSingleton();
        if (!player)
            return BSEventNotifyControl::kContinue;

        FormID playerID = player->GetFormID();
        if (event->newContainer != playerID)
            return BSEventNotifyControl::kContinue;

        auto itemBase = TESForm::LookupByID(event->baseObj);
        if (!itemBase)
            return BSEventNotifyControl::kContinue;

        auto newWeap = itemBase->As<TESObjectWEAP>();
        if (!newWeap)
            return BSEventNotifyControl::kContinue;

        if (newWeap->IsBound())
            return BSEventNotifyControl::kContinue;

        auto newType = newWeap->GetWeaponType();
        float newDamage = static_cast<float>(newWeap->GetAttackDamage());

        log::info("Pickup: {:X} dmg={} type={}", newWeap->GetFormID(), newDamage, static_cast<int>(newType));

        auto changes = player->GetInventoryChanges();
        if (!changes || !changes->entryList)
            return BSEventNotifyControl::kContinue;

        TESObjectWEAP* weakestWeap = nullptr;
        InventoryEntryData* weakestEntry = nullptr;

        for (auto& entry : *changes->entryList)
        {
            if (!entry || !entry->object)
                continue;

            auto weap = entry->object->As<TESObjectWEAP>();
            if (!weap)
                continue;

            if (weap == newWeap)
                continue;

            if (weap->GetWeaponType() != newType)
                continue;

            if (IsSafeguarded(weap, entry))
                continue;

            float dmg = static_cast<float>(weap->GetAttackDamage());
            log::info("  Candidate: {:X} dmg={}", weap->GetFormID(), dmg);

            if (!weakestWeap || dmg < static_cast<float>(weakestWeap->GetAttackDamage()))
            {
                weakestWeap = weap;
                weakestEntry = entry;
                log::info("  -> new weakest");
            }
        }

        if (weakestWeap && newDamage > static_cast<float>(weakestWeap->GetAttackDamage()))
        {
            log::info("Dropping {:X} dmg={} (holding {:X} dmg={})",
                weakestWeap->GetFormID(), static_cast<float>(weakestWeap->GetAttackDamage()),
                newWeap->GetFormID(), newDamage);

            player->DropObject(weakestWeap, nullptr, 1, nullptr, nullptr);
        }
        else if (!weakestWeap)
        {
            log::info("No weaker weapon found");
        }

        return BSEventNotifyControl::kContinue;
    }

private:
    static bool IsSafeguarded(TESObjectWEAP* weap, InventoryEntryData* entry)
    {
        if (entry->IsQuestObject())
            return true;

        if (entry->IsEnchanted())
            return true;

        if (weap->value >= 500)
            return true;

        const char* displayName = entry->GetDisplayName();
        if (displayName)
        {
            const char* baseName = weap->GetFullName();
            if (baseName && ::_stricmp(displayName, baseName) != 0)
                return true;
        }

        return false;
    }
};

void OnDataLoaded()
{
    log::info("WeaponAutoDrop: registering event sink");
    auto eventHolder = ScriptEventSourceHolder::GetSingleton();
    if (eventHolder)
    {
        auto handler = new WeaponDropHandler();
        eventHolder->AddEventSink<TESContainerChangedEvent>(handler);
    }
}

SKSEPluginInfo(
    .Version = REL::Version{ 1, 0, 0, 0 },
    .Name = "WeaponAutoDrop"sv,
    .Author = "curti"sv,
    .SupportEmail = ""sv,
    .StructCompatibility = SKSE::StructCompatibility::Independent,
    .RuntimeCompatibility = SKSE::VersionIndependence::AddressLibrary,
    .MinimumSKSEVersion = REL::Version{ 0, 0, 0, 0 }
);

SKSEPluginLoad(const LoadInterface* skse)
{
    Init(skse);
    auto logsFolder = SKSE::log::log_directory();
    if (logsFolder) {
        auto logPath = *logsFolder / "WeaponAutoDrop.log";
        auto fileSink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(logPath.string(), true);
        auto logger = std::make_shared<spdlog::logger>("global log", std::move(fileSink));
        spdlog::set_default_logger(std::move(logger));
        spdlog::set_level(spdlog::level::info);
        spdlog::flush_on(spdlog::level::info);
    }
    log::info("WeaponAutoDrop loaded");
    auto messaging = GetMessagingInterface();
    if (messaging)
    {
        messaging->RegisterListener("SKSE", [](MessagingInterface::Message* msg)
        {
            if (msg->type == MessagingInterface::kDataLoaded)
                OnDataLoaded();
        });
    }
    return true;
}
