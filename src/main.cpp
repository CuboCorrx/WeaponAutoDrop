#include <RE/Skyrim.h>
#include <SKSE/SKSE.h>

using namespace SKSE;
using namespace RE;

class WeaponDropHandler : public BSTEventSink<TESContainerChangedEvent>
{
public:
    BSEventNotifyControl ProcessEvent(const TESContainerChangedEvent* event, BSTEventSource<TESContainerChangedEvent>*) override
    {
        auto player = PlayerCharacter::GetSingleton();
        if (!player || event->newContainer != player->GetFormID())
            return BSEventNotifyControl::kContinue;

        auto itemBase = TESForm::LookupByID(event->baseObj);
        if (!itemBase) return BSEventNotifyControl::kContinue;

        auto newWeap = itemBase->As<TESObjectWEAP>();
        if (!newWeap) return BSEventNotifyControl::kContinue;
        if (newWeap->IsBound() || !newWeap->GetPlayable())
            return BSEventNotifyControl::kContinue;

        auto newType = newWeap->GetWeaponType();
        float newDamage = static_cast<float>(newWeap->GetAttackDamage());

        auto changes = player->GetInventoryChanges();
        if (!changes || !changes->entryList) return BSEventNotifyControl::kContinue;

        TESObjectWEAP* weakestWeap = nullptr;
        InventoryEntryData* weakestEntry = nullptr;

        for (auto& entry : *changes->entryList)
        {
            if (!entry || !entry->object) continue;
            auto weap = entry->object->As<TESObjectWEAP>();
            if (!weap) continue;
            if (weap == newWeap) continue;
            if (weap->GetWeaponType() != newType) continue;
            if (IsSafeguarded(weap, entry)) continue;

            float dmg = static_cast<float>(weap->GetAttackDamage());
            if (!weakestWeap || dmg < static_cast<float>(weakestWeap->GetAttackDamage()))
            {
                weakestWeap = weap;
                weakestEntry = entry;
            }
        }

        if (weakestWeap && newDamage > static_cast<float>(weakestWeap->GetAttackDamage()))
        {
            ObjectRefHandle handle = player->DropObject(weakestWeap, nullptr, 1, nullptr, nullptr);
        }

        return BSEventNotifyControl::kContinue;
    }

private:
    static bool IsSafeguarded(TESObjectWEAP* weap, InventoryEntryData* entry)
    {
        if (entry->IsQuestObject()) return true;

        if (entry->IsEnchanted()) return true;

        if (weap->value >= 500) return true;

        const char* displayName = entry->GetDisplayName();
        if (displayName)
        {
            const char* baseName = weap->GetFullName();
            if (baseName && _stricmp(displayName, baseName) != 0)
                return true;
        }

        return false;
    }
};

void OnDataLoaded()
{
    auto eventHolder = ScriptEventSourceHolder::GetSingleton();
    if (eventHolder)
    {
        auto handler = new WeaponDropHandler();
        eventHolder->AddEventSink<TESContainerChangedEvent>(handler);
    }
}

SKSEPluginLoad(const LoadInterface* skse)
{
    Init(skse);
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
