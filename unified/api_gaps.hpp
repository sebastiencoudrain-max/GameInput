#pragma once
// GameInput 1.0: evidence-only diagnostics, derived from Claude’s reviewed proposal.
// Destination prévue : unified/api_gaps.hpp.
//
// Objectif : savoir, à partir de journaux réels, quelles parties NON
// implémentées de GameInput v0/v1 un jeu appelle vraiment, avant d'en
// implémenter la moindre. Aucune réponse de l'API ne change : la façade
// continue de renvoyer E_NOTIMPL / 0 / false exactement comme en 0.1.x ;
// on compte seulement l'appel (incrément atomique relâché, uniquement si
// le journal est actif).
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>

namespace unified {
enum class ApiGap : unsigned {
    // IGameInput v0
    v0_non_gamepad_reading,      // Get*Reading avec un kind sans Gamepad
    v0_reading_callback_threshold, // RegisterReadingCallback seuil != 0 (filtré) ou kind sans Gamepad (accepté sans rappel) — 1.2
    v0_device_callback_non_gamepad, // RegisterDeviceCallback kind sans Gamepad : accepté sans périphérique — 1.2
    v0_guide_button_callback,    // retiré en 1.5 (Guide lu) ; conservé pour le format
    v0_keyboard_layout_callback,
    v0_create_dispatcher,        // retiré en 1.1 (implémenté) ; conservé pour la compatibilité des rapports
    v0_create_aggregate_device,
    v0_find_device_from_object,
    v0_find_device_from_platform_handle,
    v0_find_device_from_platform_string,
    v0_enable_oem_device_support,
    v0_set_focus_policy,         // retiré en 1.3 (implémenté) ; conservé pour la compatibilité des rapports
    // IGameInput v1
    v1_system_button_callback,   // retiré en 1.5 (Guide/Share lus) ; conservé pour le format
    v1_keyboard_layout_callback,
    v1_create_dispatcher,        // retiré en 1.1 (implémenté) ; conservé pour la compatibilité des rapports
    v1_find_device_from_platform_string,
    v1_set_focus_policy,         // retiré en 1.3 (implémenté) ; conservé pour la compatibilité des rapports
    // IGameInputDevice v0/v1
    device_battery_state,        // 1.5 : seulement sans source de batterie
    device_force_feedback,       // CreateForceFeedbackEffect, gain, motor powered
    device_haptic_motor,
    device_raw_report,           // Create/Get/Set/Send raw report, IOCTL
    device_exclusive_access,
    device_power_off,
    device_input_synchronization,
    // IGameInputReading v0/v1
    reading_non_gamepad_state,   // clavier, souris, contrôleur générique, volant, etc.
    reading_raw_report,
    count
};

inline const char* apiGapName(ApiGap g) noexcept {
    static constexpr const char* names[]={
        "v0_non_gamepad_reading","v0_reading_callback_threshold","v0_device_callback_non_gamepad","v0_guide_button_callback",
        "v0_keyboard_layout_callback","v0_create_dispatcher","v0_create_aggregate_device",
        "v0_find_device_from_object","v0_find_device_from_platform_handle","v0_find_device_from_platform_string",
        "v0_enable_oem_device_support","v0_set_focus_policy",
        "v1_system_button_callback","v1_keyboard_layout_callback","v1_create_dispatcher",
        "v1_find_device_from_platform_string","v1_set_focus_policy",
        "device_battery_state","device_force_feedback","device_haptic_motor","device_raw_report",
        "device_exclusive_access","device_power_off","device_input_synchronization",
        "reading_non_gamepad_state","reading_raw_report"};
    static_assert(sizeof(names)/sizeof(names[0])==static_cast<std::size_t>(ApiGap::count),"one name per gap");
    const auto i=static_cast<std::size_t>(g);
    return i<static_cast<std::size_t>(ApiGap::count)?names[i]:"invalid";
}

class ApiGapCounters {
public:
    static constexpr std::size_t size=static_cast<std::size_t>(ApiGap::count);
    using Snapshot=std::array<std::uint64_t,size>;
private:
    std::array<std::atomic<std::uint64_t>,size> counts_{};
    Snapshot reported_{}; // propriétaire seulement (rapport périodique)
public:
    ApiGapCounters() noexcept {for(auto& count:counts_)count.store(0,std::memory_order_relaxed);}
    void hit(ApiGap g) noexcept {
        const auto i=static_cast<std::size_t>(g);
        if(i<size)counts_[i].fetch_add(1,std::memory_order_relaxed);
    }
    std::uint64_t count(ApiGap g) const noexcept {
        const auto i=static_cast<std::size_t>(g);
        return i<size?counts_[i].load(std::memory_order_relaxed):0;
    }
    Snapshot snapshot() const noexcept {
        Snapshot s{};
        for(std::size_t i=0;i<size;++i)s[i]=counts_[i].load(std::memory_order_relaxed);
        return s;
    }
    // Propriétaire seulement. Émet une ligne par compteur non nul qui a changé
    // depuis le dernier rapport (ou tous les non nuls si final). Retourne le
    // nombre de lignes : borné par ApiGap::count, jamais par le nombre d'appels.
    template<class Emit> unsigned report(Emit&& emit,bool final) {
        const auto now=snapshot();
        unsigned lines=0;
        for(std::size_t i=0;i<size;++i){
            if(!now[i]||(!final&&now[i]==reported_[i]))continue;
            emit(apiGapName(static_cast<ApiGap>(i)),now[i]);++lines;
        }
        reported_=now;
        return lines;
    }
};
}
