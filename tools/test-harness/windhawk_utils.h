#pragma once
// Stand-in for the parts of Windhawk's windhawk_utils.h that the mod uses.
#include "wh_stub.h"

namespace WindhawkUtils {

template <typename Prototype>
inline BOOL SetFunctionHook(Prototype* targetFunction, Prototype* hookFunction,
                            Prototype** originalFunction) {
    return Wh_SetFunctionHook((void*)targetFunction, (void*)hookFunction,
                              (void**)originalFunction);
}

class StringSetting {
   public:
    StringSetting() = default;
    StringSetting(const StringSetting&) = delete;
    StringSetting& operator=(const StringSetting&) = delete;
    StringSetting(StringSetting&& other) : m_value(other.m_value) {
        other.m_value = nullptr;
    }
    ~StringSetting() {
        if (m_value) {
            Wh_FreeStringSetting(m_value);
        }
    }
    template <typename... Args>
    static StringSetting make(PCWSTR valueName, Args... args) {
        StringSetting s;
        s.m_value = Wh_GetStringSetting(valueName, args...);
        return s;
    }
    PCWSTR get() const { return m_value; }
    operator PCWSTR() const { return m_value; }

   private:
    PCWSTR m_value = nullptr;
};

}  // namespace WindhawkUtils
