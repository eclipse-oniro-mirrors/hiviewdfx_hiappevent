/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#include "scroll_jank_policy.h"
 
#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <dlfcn.h>
#include <hilog/log.h>
 
#include "hiappevent_base.h"
#include "xcollie/watchdog.h"
 
#undef LOG_DOMAIN
#define LOG_DOMAIN 0xD002D07
 
#undef LOG_TAG
#define LOG_TAG "ScrollJankPolicy"
 
namespace OHOS {
namespace HiviewDFX {
namespace {
constexpr int INVALID_PARAM = -1;
constexpr int32_t MIN_SCROLL_JANK_THRESHOLD = 33;
constexpr int32_t MAX_SCROLL_JANK_THRESHOLD = 500;
 
bool ChangeConfigToIntValue(const std::string& strValue, int& out)
{
    const int decimal = 10;
    char* end = nullptr;
    errno = 0;
    long result = strtol(strValue.c_str(), &end, decimal);
    if (strValue.empty() || *end != '\0' || errno == ERANGE ||
        result < MIN_SCROLL_JANK_THRESHOLD || result > MAX_SCROLL_JANK_THRESHOLD) {
        HILOG_ERROR(LOG_CORE, "Set scroll jank config failed, the value(%{public}s) is invalid.", strValue.c_str());
        return false;
    }
    out = static_cast<int>(result);
    return true;
}

constexpr const char* PERF_MONITOR_LIB_NAME = "libperfmonitor.z.so";
constexpr const char* SET_SCROLL_JANK_THRESHOLD_SYM = "DFX_SetScrollJankThreshold";
 
using SetScrollJankThresholdFunc = void (*)(int32_t);
 
SetScrollJankThresholdFunc GetSetScrollJankThresholdFunc()
{
    static SetScrollJankThresholdFunc func = []() -> SetScrollJankThresholdFunc {
        void* handle = dlopen(PERF_MONITOR_LIB_NAME, RTLD_NOW | RTLD_LOCAL);
        if (handle == nullptr) {
            const char* err = dlerror();
            HILOG_ERROR(LOG_CORE, "Failed to load %{public}s, error=%{public}s.",
                PERF_MONITOR_LIB_NAME, err == nullptr ? "" : err);
            return nullptr;
        }
        auto sym = reinterpret_cast<SetScrollJankThresholdFunc>(
            dlsym(handle, SET_SCROLL_JANK_THRESHOLD_SYM));
        if (sym == nullptr) {
            HILOG_ERROR(LOG_CORE, "Failed to find symbol %{public}s in %{public}s.",
                SET_SCROLL_JANK_THRESHOLD_SYM, PERF_MONITOR_LIB_NAME);
            dlclose(handle);
            return nullptr;
        }
        return sym;
    }();
    return func;
}
}
 
int ScrollJankPolicy::SetEventPolicy(const std::map<std::string, std::string>& configMap)
{
    if (configMap.empty()) {
        HILOG_WARN(LOG_CORE, "the scroll jank policy is empty.");
        return ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL;
    }

    auto it = configMap.find("scrollJankThreshold");
    if (it == configMap.end()) {
        it = configMap.find("scroll_jank_threshold");
        if (it == configMap.end()) {
            HILOG_ERROR(LOG_CORE, "Set scroll jank config failed, scrollJankThreshold is not set.");
            return ErrorCode::ERROR_INVALID_PARAM_VALUE;
        }
    }
    auto setFunc = GetSetScrollJankThresholdFunc();
    if (setFunc == nullptr) {
        HILOG_ERROR(LOG_CORE, "Failed to set scroll jank threshold, perf monitor is unavailable.");
    } else {
        setFunc(threshold);
    }

    int threshold = 0;
    if (!ChangeConfigToIntValue(it->second, threshold)) {
        return ErrorCode::ERROR_INVALID_PARAM_VALUE;
    }
    PerfMonitorAdapter::GetInstance().SetScrollJankThreshold(threshold);
    Watchdog::GetInstance().SetScrollSampleInterval(threshold);
    HILOG_INFO(LOG_CORE, "Set scroll jank threshold success, threshold: %{public}d.", threshold);
    return ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL;
}
 
int ScrollJankPolicy::SetEventPolicy(const std::map<uint8_t, uint32_t>& configMap)
{
    return INVALID_PARAM;
}
}  // HiviewDFX
}  // OHOS