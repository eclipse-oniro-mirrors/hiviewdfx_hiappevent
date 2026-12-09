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
#include "event_policy_utils.h"

#include <application_context.h>
#include <cerrno>
#include <cstring>
#include <hilog/log.h>
#include "app_event_stat.h"
#include "file_util.h"
#include "hiappevent_base.h"
#include "hiappevent_config.h"
#include "page_switch_log.h"
#include "storage_acl.h"

#undef LOG_DOMAIN
#define LOG_DOMAIN 0xD002D07

#undef LOG_TAG
#define LOG_TAG "EventPolicyUtils"

namespace OHOS {
namespace HiviewDFX {
namespace {
constexpr const char* RAW_HEAP = "/rawheap";
constexpr const char* APP_EVENT_DIR = "/eventConfig";
constexpr const char* PAGE_SWITCH_CONFIG = "pageSwitchLogEnable";
constexpr int32_t CONFIG_BOOL_ENUM_BOUNDARY = 1;
constexpr const char* PUBLISH_ON_NEXT_LAUNCH_CONFIG = "publishOnNextLaunch";
enum PageSwitchLogEnableCode : int {
    ADDRESS_SANITIZER_ENABLE = 0,
    APP_CRASH_ENABLE = 1,
    APP_FREEZE_ENABLE = 2,
    RESOURCE_OVERLIMIT_ENABLE = 3,
    UNKNOWN = 4
};

void MigrateConfigDir(const std::string& oldDir, const std::string& newDir)
{
    if (!FileUtil::IsFileExists(oldDir) || oldDir == newDir) {
        return;
    }
    errno = 0;
    if (FileUtil::RenameFile(oldDir, newDir) != 0) {
        HILOG_ERROR(LOG_CORE, "failed to migrate config dir from %{public}s to %{public}s, err:%{public}d",
            oldDir.c_str(), newDir.c_str(), errno);
    }
}

PageSwitchLogEnableCode GetPageSwitchLogEnableCode(const std::string& eventName)
{
    static const std::map<std::string, PageSwitchLogEnableCode> typeMap = {
        {"ADDRESS_SANITIZER", PageSwitchLogEnableCode::ADDRESS_SANITIZER_ENABLE},
        {"APP_CRASH", PageSwitchLogEnableCode::APP_CRASH_ENABLE},
        {"APP_FREEZE", PageSwitchLogEnableCode::APP_FREEZE_ENABLE},
        {"RESOURCE_OVERLIMIT", PageSwitchLogEnableCode::RESOURCE_OVERLIMIT_ENABLE}
    };
    auto it = typeMap.find(eventName);
    return (it != typeMap.end()) ? it->second : PageSwitchLogEnableCode::UNKNOWN;
}
}

EventPolicyUtils& EventPolicyUtils::GetInstance()
{
    static EventPolicyUtils instance;
    return instance;
}

int EventPolicyUtils::ConfigPageSwitch(const std::string& eventName, std::map<std::string, std::string>& configMap)
{
    if (configMap.empty()) {
        HILOG_WARN(LOG_CORE, "the configMap is empty when config page switch %{public}s.", eventName.c_str());
        return ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL;
    }
    auto value = configMap.find(PAGE_SWITCH_CONFIG);
    if (value == configMap.end()) {
        HILOG_ERROR(LOG_CORE, "pageSwitchLogEnable param does not exist.");
        return ErrorCode::ERROR_INVALID_PARAM_VALUE;
    }
    auto cfgCode = GetPageSwitchLogEnableCode(eventName);
    if (cfgCode == PageSwitchLogEnableCode::UNKNOWN) {
        HILOG_ERROR(LOG_CORE, "failed to config pageSwitchLogEnable, %{public}s is invalid.", eventName.c_str());
        return ErrorCode::ERROR_INVALID_PARAM_VALUE;
    }
    std::string property = PAGE_SWITCH_CONFIG + std::to_string(static_cast<int>(cfgCode));
    std::string enableValue = value->second;
    std::map<std::string, std::string> curConf = {{property, enableValue}};
    configMap.erase(PAGE_SWITCH_CONFIG);
    std::string configDir = GetConfigDir(APP_EVENT_DIR);
    if (configDir.empty()) {
        HILOG_ERROR(LOG_CORE, "failed to get event config dir");
        return ErrorCode::ERROR_UNKNOWN;
    }
    auto res = SaveEventConfig(configDir, curConf);
    if (res == ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL) {
        SetPageSwitchStatus(GetCurSysPageSwitchStatus(configDir));
        AppEventStat::RecordConfigEnumStat(eventName, PAGE_SWITCH_CONFIG,
            enableValue == "true" ? 1 : 0, CONFIG_BOOL_ENUM_BOUNDARY);
    }
    return res;
}

std::string EventPolicyUtils::GetConfigDir(const std::string& subDir)
{
#ifdef FUZZ_TEST
    return "/data/test/fuzz/hiappevent"; // valid path without IPC, unblocks policy paths
#else
    auto context = OHOS::AbilityRuntime::Context::GetApplicationContext();
    if (!context || context->GetFilesDir().empty()) {
        HILOG_ERROR(LOG_CORE, "Context is null or files dir is empty.");
        return "";
    }
    std::string filesDir = context->GetFilesDir();
    std::string cacheDir = context->GetCacheDir();
    std::string newConfigDir = filesDir + subDir;
    if (subDir == RAW_HEAP) {
        newConfigDir = cacheDir + subDir;
    }
    if (!FileUtil::IsFileExists(newConfigDir) && !FileUtil::ForceCreateDirectory(newConfigDir)) {
        HILOG_ERROR(LOG_CORE, "failed to create dir=%{public}s", newConfigDir.c_str());
        return "";
    }
#ifndef HIAPPEVENT_TEST
    static std::once_flag onceConfig;
    std::call_once(onceConfig, [&filesDir, &cacheDir]() {
        MigrateConfigDir(cacheDir + APP_EVENT_DIR, filesDir + APP_EVENT_DIR);
    });
#else
    MigrateConfigDir(cacheDir + APP_EVENT_DIR, filesDir + APP_EVENT_DIR);
#endif
    if (OHOS::StorageDaemon::AclSetAccess(newConfigDir, "u:1201:rwx") != 0) {
        HILOG_ERROR(LOG_CORE, "failed to set acl access dir=%{public}s", newConfigDir.c_str());
        return "";
    }
    return newConfigDir;
#endif
}

bool EventPolicyUtils::GetEventPageSwitchStatus(const std::string& eventName)
{
    auto cfgCode = GetPageSwitchLogEnableCode(eventName);
    if (cfgCode == PageSwitchLogEnableCode::UNKNOWN) {
        HILOG_ERROR(LOG_CORE, "%{public}s event is not support page switch log.", eventName.c_str());
        return false;
    }
    std::string configDir = GetConfigDir(APP_EVENT_DIR);
    if (configDir.empty()) {
        HILOG_ERROR(LOG_CORE, "failed to get sandbox config dir");
        return false;
    }
    std::string property =
        std::string("user.event_config.") + PAGE_SWITCH_CONFIG + std::to_string(static_cast<int>(cfgCode));
    std::string value;
    if (!FileUtil::GetDirXattr(configDir, property, value)) {
        HILOG_WARN(LOG_CORE, "failed to get dir cfg xattr.");
        return false;
    }
    RemoveEventConfig(configDir, property);
    
    auto pos = value.find(",");
    if (pos == std::string::npos || pos >= value.size() - 1) {
        HILOG_WARN(LOG_CORE, "failed to parse history enable status. the status format is error.");
        return false;
    }
    return value.substr(pos + 1) == "true";
}

bool EventPolicyUtils::GetPublishOnNextLaunchStatus()
{
    std::string configDir = GetConfigDir(APP_EVENT_DIR);
    if (configDir.empty()) {
        HILOG_ERROR(LOG_CORE, "failed to get sandbox config dir");
        return false;
    }
    std::string property = std::string("user.event_config.") + PUBLISH_ON_NEXT_LAUNCH_CONFIG;
    std::string value;
    if (!FileUtil::GetDirXattr(configDir, property, value)) {
        HILOG_INFO(LOG_CORE, "failed to get dir cfg xattr about publish on next launch.");
        return false;
    }
    return value == "true";
}

int EventPolicyUtils::SaveEventConfig(const std::string& configDir, const std::map<std::string, std::string>& configMap,
    bool needRunningId)
{
    std::string runningId = GetRunningId();
    if (needRunningId && runningId.empty()) {
        runningId = HiAppEventConfig::GetInstance().GetRunningId();
        if (runningId.empty()) {
            return ErrorCode::ERROR_UNKNOWN;
        }
        SetRunningId(runningId);
    }

    for (const auto& config : configMap) {
        std::string property = "user.event_config." + config.first;
        std::string newValue = needRunningId ? runningId + "," + config.second : config.second;
        if (!FileUtil::SetDirXattr(configDir, property, newValue)) {
            int savedErrno = errno;
            char errBuf[256] = {0};
            (void)strerror_r(savedErrno, errBuf, sizeof(errBuf));
            HILOG_ERROR(LOG_CORE, "failed to SetDirXattr, dir: %{public}s, property: %{public}s, newValue: %{public}s,"
                " err: %{public}s, errno: %{public}d", configDir.c_str(), property.c_str(), newValue.c_str(),
                errBuf, savedErrno);
            return ErrorCode::ERROR_UNKNOWN;
        } else {
            HILOG_INFO(LOG_CORE, "succeed to UpdateProperty, property: %{public}s, newValue: %{public}s",
                property.c_str(), newValue.c_str());
        }
    }
    return ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL;
}

bool EventPolicyUtils::GetCurSysPageSwitchStatus(const std::string& configDir)
{
    std::vector<PageSwitchLogEnableCode> cfgCodes = {
        ADDRESS_SANITIZER_ENABLE,
        APP_CRASH_ENABLE,
        APP_FREEZE_ENABLE,
        RESOURCE_OVERLIMIT_ENABLE
    };
    std::string value;
    for (const auto& cfgCode : cfgCodes) {
        std::string property =
            std::string("user.event_config.") + PAGE_SWITCH_CONFIG + std::to_string(static_cast<int>(cfgCode));
        if (!FileUtil::GetDirXattr(configDir, property, value)) {
            continue;
        }
        auto pos = value.find(",");
        if (pos == std::string::npos || pos >= value.size() - 1) {
            HILOG_WARN(LOG_CORE, "failed to parse history enable status. the value format is error.");
            continue;
        }
        if (value.substr(0, pos) == GetRunningId() && value.substr(pos + 1) == "true") {
            return true;
        }
    }
    return false;
}

void EventPolicyUtils::RemoveEventConfig(const std::string& configDir, const std::string& property)
{
    std::string historyRunningId;
    if (!FileUtil::GetDirXattr(configDir, property, historyRunningId)) {
        HILOG_WARN(LOG_CORE, "failed to get dir runningId xattr, clear history enable status failed.");
        return;
    }
    auto pos = historyRunningId.find(",");
    if (pos == std::string::npos) {
        HILOG_WARN(LOG_CORE, "failed to clear history enable status. the value format is error.");
        return;
    }

    historyRunningId = historyRunningId.substr(0, pos);
    if (GetRunningId().empty()) {
        SetRunningId(HiAppEventConfig::GetInstance().GetRunningId());
    }
    if (GetRunningId() != historyRunningId) {
        if (!FileUtil::RemoveDirXattr(configDir, property)) {
            HILOG_WARN(LOG_CORE, "failed to clear history enable status.");
        }
    }
}

std::string EventPolicyUtils::GetRunningId()
{
    std::shared_lock<std::shared_mutex> lock(rwMutex_);
    return runningId_;
}

void EventPolicyUtils::SetRunningId(const std::string& id)
{
    std::unique_lock<std::shared_mutex> lock(rwMutex_);
    runningId_ = id;
}
}  // HiviewDFX
}  // OHOS