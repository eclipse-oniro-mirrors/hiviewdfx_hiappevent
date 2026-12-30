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
#include "napi_external_log_mgr.h"

#include "hilog/log.h"
#include "napi_external_log_container.h"
#include "napi_external_log_wrapper.h"
#include "napi_util.h"

#undef LOG_DOMAIN
#define LOG_DOMAIN 0xD002D07
#undef LOG_TAG
#define LOG_TAG "NapiExtLogMgr"

namespace OHOS {
namespace HiviewDFX {
namespace {
constexpr size_t CALLBACK_PARAM_NUM = 1;
struct EnvCleanupArg {
    std::shared_ptr<NapiExternalLogMgr> logMgr;
};

napi_value CreateContainerObj(napi_env env, const std::vector<ExternalLogWrapperInfo>& logInfos)
{
    napi_value containerConstructor = NapiUtil::GetReferenceValue(env,
        NapiExternalLogContainer::constructor_);
    if (containerConstructor == nullptr) {
        HILOG_ERROR(LOG_CORE, "container constructor is nullptr when OnCapacityReached.");
        return nullptr;
    }
    napi_value containerObj = nullptr;
    if (napi_new_instance(env, containerConstructor, 0, nullptr, &containerObj) != napi_ok
        || containerObj == nullptr) {
        HILOG_ERROR(LOG_CORE, "failed to create container when OnCapacityReached.");
        return nullptr;
    }
    auto container = std::make_unique<NapiExternalLogContainer>(logInfos);
    napi_status status = napi_wrap(env, containerObj, container.get(),
        [](napi_env env, void* data, void* hint) {
            delete static_cast<NapiExternalLogContainer*>(data);
        },
        nullptr, nullptr);
    if (status != napi_ok) {
        HILOG_ERROR(LOG_CORE, "failed to wrap container when OnCapacityReached.");
        return nullptr;
    }
    container.release();
    return containerObj;
}

void NotifyCapacityReached(const std::shared_ptr<OnCapacityReachedContext>& context,
    const std::vector<ExternalLogWrapperInfo>& logInfos)
{
    napi_env env = context->env;
    if (env == nullptr) {
        HILOG_ERROR(LOG_CORE, "env is nullptr when OnCapacityReached.");
        return;
    }
    napi_handle_scope scope = nullptr;
    if (napi_open_handle_scope(env, &scope) != napi_ok || scope == nullptr) {
        HILOG_ERROR(LOG_CORE, "failed to open handle scope when OnCapacityReached.");
        return;
    }

    napi_value callback = NapiUtil::GetReferenceValue(env, context->onCapacityReached);
    if (callback == nullptr) {
        HILOG_ERROR(LOG_CORE, "callback is nullptr when OnCapacityReached.");
        napi_close_handle_scope(env, scope);
        return;
    }

    napi_value containerObj = CreateContainerObj(env, logInfos);
    if (containerObj == nullptr) {
        napi_close_handle_scope(env, scope);
        return;
    }
    napi_value argv[CALLBACK_PARAM_NUM] = { containerObj };
    napi_value ret = nullptr;
    napi_call_function(env, nullptr, callback, CALLBACK_PARAM_NUM, argv, &ret);
    napi_close_handle_scope(env, scope);
}
}

OnCapacityReachedContext::~OnCapacityReachedContext()
{
    if (env == nullptr) {
        return;
    }
    auto task = [env = env, onCapacityReached = onCapacityReached, logManagerRef = logManagerRef]() {
        if (onCapacityReached != nullptr) {
            napi_delete_reference(env, onCapacityReached);
        }
        if (logManagerRef != nullptr) {
            napi_delete_reference(env, logManagerRef);
        }
    };
    if (napi_send_event(env, task, napi_eprio_high) != napi_ok) {
        HILOG_ERROR(LOG_CORE, "failed to send event when ~OnCapacityReachedContext");
    }
}

void OnCapacityReachedContext::Cleanup()
{
    if (env == nullptr) {
        return;
    }
    if (onCapacityReached != nullptr) {
        napi_delete_reference(env, onCapacityReached);
        onCapacityReached = nullptr;
    }
    if (logManagerRef != nullptr) {
        napi_delete_reference(env, logManagerRef);
        logManagerRef = nullptr;
    }
    env = nullptr;
}

NapiExternalLogMgr::~NapiExternalLogMgr()
{
    std::lock_guard<std::mutex> lock(mutex_);
    context_ = nullptr;
}

void NapiExternalLogMgr::InitCallback(napi_env env, napi_value logManagerObj)
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (context_ == nullptr) {
        context_ = std::make_shared<OnCapacityReachedContext>();
    }
    context_->env = env;
    context_->logManagerRef = NapiUtil::CreateReference(env, logManagerObj);

    napi_value callback = NapiUtil::GetProperty(env, logManagerObj, "onCapacityReached");
    if (callback != nullptr && NapiUtil::IsFunction(env, callback)) {
        context_->onCapacityReached = NapiUtil::CreateReference(env, callback);
    }
}

bool NapiExternalLogMgr::RegisterEnvCleanupHook(napi_env env, const std::shared_ptr<NapiExternalLogMgr>& logMgr)
{
    if (env == nullptr || logMgr == nullptr) {
        return false;
    }
    auto* cleanupArg = new(std::nothrow) EnvCleanupArg{logMgr};
    if (cleanupArg == nullptr) {
        HILOG_ERROR(LOG_CORE, "failed to allocate env cleanup arg.");
        logMgr->DisableCallback();
        return false;
    }
    if (napi_add_env_cleanup_hook(env, NapiExternalLogMgr::OnEnvCleanup, cleanupArg) != napi_ok) {
        HILOG_ERROR(LOG_CORE, "failed to add env cleanup hook.");
        delete cleanupArg;
        logMgr->DisableCallback();
        return false;
    }
    return true;
}

void NapiExternalLogMgr::DisableCallback()
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (context_ != nullptr) {
        context_->Cleanup();
    }
}

void NapiExternalLogMgr::OnEnvCleanup(void* arg)
{
    auto* cleanupArg = static_cast<EnvCleanupArg*>(arg);
    if (cleanupArg == nullptr) {
        HILOG_ERROR(LOG_CORE, "env cleanup arg is nullptr.");
        return;
    }
    auto logMgr = cleanupArg->logMgr;
    delete cleanupArg;
    if (logMgr == nullptr) {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(logMgr->mutex_);
        if (logMgr->context_ != nullptr) {
            logMgr->context_->Cleanup();
        }
    }
    if (!AppEventExternalLogManager::GetInstance().UnregisterCallback(logMgr)) {
        HILOG_WARN(LOG_CORE, "failed to unregister external log callback.");
    }
}

void NapiExternalLogMgr::OnCapacityReached(const std::vector<ExternalLogWrapperInfo>& logInfos)
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (context_ == nullptr || context_->env == nullptr || context_->onCapacityReached == nullptr) {
        return;
    }

    auto work = [logInfos, context = context_]() {
        NotifyCapacityReached(context, logInfos);
    };
    if (napi_send_event(context_->env, work, napi_eprio_high) != napi_ok) {
        HILOG_ERROR(LOG_CORE, "failed to send event when OnCapacityReached");
    }
}

} // namespace HiviewDFX
} // namespace OHOS