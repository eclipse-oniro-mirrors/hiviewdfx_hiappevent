/*
 * Copyright (c) 2022-2026 Huawei Device Co., Ltd.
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
#include "app_event_external_log_manager.h"
#include "hiappevent_base.h"
#include "app_event_stat.h"
#include "hiappevent_facade.h"
#include "hilog/log.h"
#include "napi_app_event_holder.h"
#include "napi_config_builder.h"
#include "napi_external_log_container.h"
#include "napi_external_log_mgr.h"
#include "napi_external_log_wrapper.h"
#include "napi_error.h"
#include "napi_hiappevent_builder.h"
#include "napi_hiappevent_config.h"
#include "napi_hiappevent_processor.h"
#include "napi_hiappevent_userinfo.h"
#include "napi_hiappevent_init.h"
#include "napi_hiappevent_watch.h"
#include "napi_hiappevent_write.h"
#include "napi_param_builder.h"
#include "napi_util.h"

#undef LOG_DOMAIN
#define LOG_DOMAIN 0xD002D07

#undef LOG_TAG
#define LOG_TAG "Napi"

using namespace OHOS::HiviewDFX;

namespace {
constexpr size_t MAX_PARAM_NUM = 4;
constexpr int WRITE_SUCCESS = 0;
constexpr int WRITE_FAILED = 1;
constexpr int32_t REG_LOG_MGR_RETCODE_UNKNOWN = 0;
constexpr int32_t REG_LOG_MGR_RETCODE_INVALID_PARAM = 1;
constexpr int32_t REG_LOG_MGR_RETCODE_ALREADY_REGISTERED = 2;
constexpr int32_t MAX_REG_LOG_MGR_RETCODE = REG_LOG_MGR_RETCODE_ALREADY_REGISTERED;
}

static napi_value AddProcessor(napi_env env, napi_callback_info info)
{
    napi_value params[MAX_PARAM_NUM] = { 0 };
    size_t paramNum = NapiUtil::GetCbInfo(env, info, params);
    if (paramNum < 1) { // The min num of params for addProcessor is 1
        NapiUtil::ThrowError(env, NapiError::ERR_PARAM, NapiUtil::CreateParamCntErrMsg(1, paramNum));
        return nullptr;
    }
    napi_value id = nullptr;
    if (!NapiHiAppEventProcessor::AddProcessor(env, params[0], id)) {
        HILOG_ERROR(LOG_CORE, "failed to add processor");
    }
    return id;
}

static napi_value AddProcessorFromConfig(napi_env env, napi_callback_info info)
{
    napi_value params[MAX_PARAM_NUM] = { 0 };
    size_t paramNum = NapiUtil::GetCbInfo(env, info, params);
    if (paramNum < 1) { // The min num of params for AddProcessorFromConfig is 1
        NapiUtil::ThrowError(env, NapiError::ERR_PARAM, NapiUtil::CreateParamCntErrMsg(1, paramNum));
        return nullptr;
    }
    napi_valuetype nameType = NapiUtil::GetType(env, params[0]);
    if (nameType == napi_null || nameType == napi_undefined) {
        NapiUtil::ThrowError(env, NapiError::ERR_PARAM, NapiUtil::CreateParamRequiredErrMsg(0));
        return nullptr;
    }
    if (!NapiUtil::IsString(env, params[0])) {
        NapiUtil::ThrowError(env, NapiError::ERR_PARAM,
            NapiUtil::CreateParamTypeErrMsg(0, "string", NapiUtil::GetTypeName(nameType)));
        return nullptr;
    }
    if (paramNum > 1 && !NapiUtil::IsString(env, params[1])) { // for configName
        NapiUtil::ThrowError(env, NapiError::ERR_PARAM,
            NapiUtil::CreateParamTypeErrMsg(1, "string", NapiUtil::GetTypeName(env, params[1])));
        return nullptr;
    }

    auto asyncContextPtr = new(std::nothrow) NapiHiAppEventProcessor::AddProcessorFromConfigAsyncContext;
    if (asyncContextPtr == nullptr) {
        HILOG_ERROR(LOG_CORE, "failed to new asyncContext in addProcessorFromConfig.");
        return nullptr;
    }
    auto asyncContext = std::unique_ptr<NapiHiAppEventProcessor::AddProcessorFromConfigAsyncContext>(asyncContextPtr);
    asyncContext->processorName = NapiUtil::GetString(env, params[0]);
    asyncContext->configName = paramNum > 1 ? NapiUtil::GetString(env, params[1]) : asyncContext->configName;

    napi_value promise = nullptr;
    if (napi_create_promise(env, &asyncContext->deferred, &promise) != napi_ok) {
        HILOG_ERROR(LOG_CORE, "failed to create promise.");
        return nullptr;
    }

    NapiHiAppEventProcessor::AddProcessorFromConfig(env, std::move(asyncContext));
    return promise;
}

static napi_value RemoveProcessor(napi_env env, napi_callback_info info)
{
    napi_value params[MAX_PARAM_NUM] = { 0 };
    size_t paramNum = NapiUtil::GetCbInfo(env, info, params);
    if (paramNum < 1) { // The min num of params for removeProcessor is 1
        NapiUtil::ThrowError(env, NapiError::ERR_PARAM, NapiUtil::CreateParamCntErrMsg(1, paramNum));
        return nullptr;
    }
    if (!NapiHiAppEventProcessor::RemoveProcessor(env, params[0])) {
        HILOG_ERROR(LOG_CORE, "failed to remove processor");
    }
    return nullptr;
}

static napi_value Write(napi_env env, napi_callback_info info)
{
    napi_value params[MAX_PARAM_NUM] = { 0 };
    size_t paramNum = NapiUtil::GetCbInfo(env, info, params);
    NapiHiAppEventBuilder builder;
    auto appEventPack = builder.BuildV9(env, params, paramNum);
    if (appEventPack == nullptr) {
        HILOG_ERROR(LOG_CORE, "failed to build appEventPack.");
        return nullptr;
    }

    auto asyncContextPtr = new(std::nothrow) NapiHiAppEventWrite::HiAppEventAsyncContext(env);
    if (asyncContextPtr == nullptr) {
        HILOG_ERROR(LOG_CORE, "failed to new asyncContext in write.");
        napi_delete_reference(env, builder.GetCallback());
        return nullptr;
    }
    auto asyncContext = std::unique_ptr<NapiHiAppEventWrite::HiAppEventAsyncContext>(asyncContextPtr);
    asyncContext->appEventPack = appEventPack;
    asyncContext->result = builder.GetResult();
    asyncContext->callback = builder.GetCallback();
    asyncContext->isV9 = true;

    // if the build is successful, the event verification is performed
    if (asyncContext->result >= 0) {
        if (auto ret = AppEventVerifyFacade::VerifyTheAppEvent(asyncContext->appEventPack); ret != 0) {
            asyncContext->result = ret;
        }
    }

    napi_value promise = nullptr;
    if (asyncContext->callback == nullptr && napi_create_promise(env, &asyncContext->deferred, &promise) != napi_ok) {
        HILOG_ERROR(LOG_CORE, "callback is null, failed to create promise.");
        return nullptr;
    }

    NapiHiAppEventWrite::Write(env, std::move(asyncContext));
    return promise;
}

static napi_value Configure(napi_env env, napi_callback_info info)
{
    napi_value params[MAX_PARAM_NUM] = { 0 };
    size_t paramNum = NapiUtil::GetCbInfo(env, info, params);
    if (paramNum < 1) { // The min num of params for configure is 1
        NapiUtil::ThrowError(env, NapiError::ERR_PARAM, NapiUtil::CreateParamCntErrMsg(1, paramNum));
        return nullptr;
    }
    if (!NapiHiAppEventConfig::Configure(env, params[0], true)) {
        HILOG_ERROR(LOG_CORE, "failed to configure HiAppEvent");
    }
    return nullptr;
}

static napi_value SetUserId(napi_env env, napi_callback_info info)
{
    napi_value params[MAX_PARAM_NUM] = { 0 };
    size_t paramNum = NapiUtil::GetCbInfo(env, info, params);
    if (paramNum < 2) { // The min num of params for setUserId is 2
        NapiUtil::ThrowError(env, NapiError::ERR_PARAM, NapiUtil::CreateParamCntErrMsg(2, paramNum));
        return nullptr;
    }
    if (!NapiHiAppEventUserInfo::SetUserId(env, params[0], params[1])) {
        HILOG_ERROR(LOG_CORE, "failed to set userId");
    }
    return nullptr;
}

static napi_value GetUserId(napi_env env, napi_callback_info info)
{
    napi_value params[MAX_PARAM_NUM] = { 0 };
    size_t paramNum = NapiUtil::GetCbInfo(env, info, params);
    if (paramNum < 1) { // The min num of params for getUserId is 1
        NapiUtil::ThrowError(env, NapiError::ERR_PARAM, NapiUtil::CreateParamCntErrMsg(1, paramNum));
        return nullptr;
    }

    napi_value userId = nullptr;
    if (!NapiHiAppEventUserInfo::GetUserId(env, params[0], userId)) {
        HILOG_ERROR(LOG_CORE, "failed to get userId");
    }
    return userId;
}

static napi_value SetUserProperty(napi_env env, napi_callback_info info)
{
    napi_value params[MAX_PARAM_NUM] = { 0 };
    size_t paramNum = NapiUtil::GetCbInfo(env, info, params);
    if (paramNum < 2) { // The min num of params for setUserProperty is 2
        NapiUtil::ThrowError(env, NapiError::ERR_PARAM, NapiUtil::CreateParamCntErrMsg(2, paramNum));
        return nullptr;
    }
    if (!NapiHiAppEventUserInfo::SetUserProperty(env, params[0], params[1])) {
        HILOG_ERROR(LOG_CORE, "failed to set userProperty");
    }
    return nullptr;
}

static napi_value GetUserProperty(napi_env env, napi_callback_info info)
{
    napi_value params[MAX_PARAM_NUM] = { 0 };
    size_t paramNum = NapiUtil::GetCbInfo(env, info, params);
    if (paramNum < 1) { // The min num of params for getUserProperty is 1
        NapiUtil::ThrowError(env, NapiError::ERR_PARAM, NapiUtil::CreateParamCntErrMsg(1, paramNum));
        return nullptr;
    }

    napi_value userProperty = nullptr;
    if (!NapiHiAppEventUserInfo::GetUserProperty(env, params[0], userProperty)) {
        HILOG_ERROR(LOG_CORE, "failed to get userProperty");
    }
    return userProperty;
}

static napi_value ClearData(napi_env env, napi_callback_info info)
{
    uint64_t beginTime = static_cast<uint64_t>(AppEventUtilityFacade::GetElapsedMilliSecondsSinceBoot());
    AppEventStoreFacade::ClearData(NapiHiAppEventConfig::GetStorageDir());
    int ret = AppEventUtilityFacade::WriteApiEndMetric("clearData", beginTime, WRITE_SUCCESS, NapiError::ERR_OK);
    HILOG_INFO(LOG_CORE, "clear data write api end metric ret:%{public}d", ret);
    return NapiUtil::CreateUndefined(env);
}

static napi_value AddWatcher(napi_env env, napi_callback_info info)
{
    uint64_t beginTime = static_cast<uint64_t>(AppEventUtilityFacade::GetElapsedMilliSecondsSinceBoot());
    napi_value params[MAX_PARAM_NUM] = { 0 };
    size_t paramNum = NapiUtil::GetCbInfo(env, info, params);
    if (paramNum < 1) { // The min num of params for addWatcher is 1
        AppEventUtilityFacade::WriteApiEndEventAsync("addWatcher", beginTime, WRITE_FAILED, NapiError::ERR_PARAM,
            ApiType::NAPI);
        NapiUtil::ThrowError(env, NapiError::ERR_PARAM, NapiUtil::CreateParamCntErrMsg(1, paramNum));
        return nullptr;
    }
    return NapiHiAppEventWatch::AddWatcher(env, params[0], beginTime);
}

static napi_value RemoveWatcher(napi_env env, napi_callback_info info)
{
    uint64_t beginTime = static_cast<uint64_t>(AppEventUtilityFacade::GetElapsedMilliSecondsSinceBoot());
    napi_value params[MAX_PARAM_NUM] = { 0 };
    size_t paramNum = NapiUtil::GetCbInfo(env, info, params);
    if (paramNum < 1) { // The min num of params for removeWatcher is 1
        AppEventUtilityFacade::WriteApiEndEventAsync("removeWatcher", beginTime, WRITE_FAILED, NapiError::ERR_PARAM,
            ApiType::NAPI);
        NapiUtil::ThrowError(env, NapiError::ERR_PARAM, NapiUtil::CreateParamCntErrMsg(1, paramNum));
        return nullptr;
    }
    return NapiHiAppEventWatch::RemoveWatcher(env, params[0], beginTime);
}

static napi_value SetEventParam(napi_env env, napi_callback_info info)
{
    napi_value params[MAX_PARAM_NUM] = { 0 };
    size_t paramNum = NapiUtil::GetCbInfo(env, info, params);
    NapiParamBuilder builder;
    auto appEventPack = builder.BuildEventParam(env, params, paramNum);
    if (appEventPack == nullptr) {
        HILOG_ERROR(LOG_CORE, "failed to build appEventPack.");
        return nullptr;
    }

    auto asyncContextPtr = new(std::nothrow) NapiHiAppEventWrite::HiAppEventAsyncContext(env);
    if (asyncContextPtr == nullptr) {
        HILOG_ERROR(LOG_CORE, "failed to new asyncContext in setEventParam.");
        return nullptr;
    }
    auto asyncContext = std::unique_ptr<NapiHiAppEventWrite::HiAppEventAsyncContext>(asyncContextPtr);
    asyncContext->appEventPack = appEventPack;
    asyncContext->result = builder.GetResult();

    napi_value promise = nullptr;
    if (napi_create_promise(env, &asyncContext->deferred, &promise) != napi_ok) {
        HILOG_ERROR(LOG_CORE, "failed to create promise.");
        return nullptr;
    }

    NapiHiAppEventWrite::SetEventParam(env, std::move(asyncContext));
    return promise;
}

static napi_value SetEventConfig(napi_env env, napi_callback_info info)
{
    napi_value params[MAX_PARAM_NUM] = { 0 };
    size_t paramNum = NapiUtil::GetCbInfo(env, info, params);
    NapiConfigBuilder builder;
    auto eventConfigPack = builder.BuildEventConfig(env, params, paramNum);
    if (eventConfigPack == nullptr) {
        HILOG_ERROR(LOG_CORE, "failed to build eventConfigPack.");
        return nullptr;
    }

    auto asyncContextPtr = new(std::nothrow) NapiHiAppEventConfig::HiAppEventConfigAsyncContext;
    if (asyncContextPtr == nullptr) {
        HILOG_ERROR(LOG_CORE, "failed to new asyncContext in setEventConfig.");
        return nullptr;
    }
    auto asyncContext = std::unique_ptr<NapiHiAppEventConfig::HiAppEventConfigAsyncContext>(asyncContextPtr);
    asyncContext->eventConfigPack = std::move(eventConfigPack);

    napi_value promise = nullptr;
    if (napi_create_promise(env, &asyncContext->deferred, &promise) != napi_ok) {
        HILOG_ERROR(LOG_CORE, "failed to create promise.");
        return nullptr;
    }

    NapiHiAppEventConfig::SetEventConfig(env, std::move(asyncContext));
    return promise;
}

static napi_value ConfigEventPolicy(napi_env env, napi_callback_info info)
{
    napi_value params[MAX_PARAM_NUM] = { 0 };
    size_t paramNum = NapiUtil::GetCbInfo(env, info, params);
    if (paramNum < 1) {  // The min num of params for configEventPolicy is 1
        NapiUtil::ThrowError(env, NapiError::ERR_PARAM, NapiUtil::CreateParamCntErrMsg(1, paramNum));
        return nullptr;
    }

    auto asyncContextPtr = new(std::nothrow) NapiHiAppEventConfig::HiAppEventConfigAsyncContext;
    if (asyncContextPtr == nullptr) {
        HILOG_ERROR(LOG_CORE, "failed to new asyncContext in configEventPolicy.");
        return nullptr;
    }
    auto asyncContext = std::unique_ptr<NapiHiAppEventConfig::HiAppEventConfigAsyncContext>(asyncContextPtr);
    NapiConfigBuilder builder;
    asyncContext->eventPolicyPack = builder.BuildEventPolicy(env, params[0]);
    napi_value promise = nullptr;
    if (napi_create_promise(env, &asyncContext->deferred, &promise) != napi_ok) {
        HILOG_ERROR(LOG_CORE, "failed to create promise.");
        return nullptr;
    }

    NapiHiAppEventConfig::ConfigEventPolicy(env, std::move(asyncContext));
    return promise;
}

static bool IsValidLogMgrParam(napi_env env, napi_value params[], size_t paramNum)
{
    if (paramNum < 1) { // The min num of params for RegisterExternalLogManager is 1
        NapiUtil::ThrowError(env, NapiError::ERR_PARAM, NapiUtil::CreateParamCntErrMsg(1, paramNum));
        return false;
    }
    napi_valuetype mgrType = NapiUtil::GetType(env, params[0]);
    if (mgrType == napi_null || mgrType == napi_undefined) {
        NapiUtil::ThrowError(env, NapiError::ERR_PARAM, NapiUtil::CreateParamRequiredErrMsg(0));
        return false;
    }
    if (!NapiUtil::IsObject(env, params[0])) {
        NapiUtil::ThrowError(env, NapiError::ERR_PARAM,
            NapiUtil::CreateParamTypeErrMsg(0, "object", NapiUtil::GetTypeName(mgrType)));
        return false;
    }
    napi_value callback = NapiUtil::GetProperty(env, params[0], "onCapacityReached");
    if (callback == nullptr) {
        NapiUtil::ThrowError(env, NapiError::ERR_PARAM,
            NapiUtil::CreatePropertyRequiredErrMsg(0, "onCapacityReached"));
        return false;
    }
    napi_valuetype callbackType = NapiUtil::GetType(env, callback);
    if (callbackType == napi_null || callbackType == napi_undefined) {
        NapiUtil::ThrowError(env, NapiError::ERR_PARAM,
            NapiUtil::CreatePropertyRequiredErrMsg(0, "onCapacityReached"));
        return false;
    }
    if (!NapiUtil::IsFunction(env, callback)) {
        NapiUtil::ThrowError(env, NapiError::ERR_PARAM,
            NapiUtil::CreatePropertyTypeErrMsg(0, "onCapacityReached", "function",
                NapiUtil::GetTypeName(callbackType)));
        return false;
    }
    return true;
}

static napi_value RegisterExternalLogManager(napi_env env, napi_callback_info info)
{
    ApiCallScopedStat stat("registerExternalLogManager", ApiType::NAPI, MAX_REG_LOG_MGR_RETCODE);
    napi_value params[MAX_PARAM_NUM] = { 0 };
    size_t paramNum = NapiUtil::GetCbInfo(env, info, params);
    if (!IsValidLogMgrParam(env, params, paramNum)) {
        stat.SetErrorCode(REG_LOG_MGR_RETCODE_INVALID_PARAM);
        return nullptr;
    }
    auto logMgr = std::make_shared<NapiExternalLogMgr>();
    logMgr->InitCallback(env, params[0]);
    if (!AppEventExternalLogManager::GetInstance().RegisterCallback(logMgr)) {
        stat.SetErrorCode(REG_LOG_MGR_RETCODE_ALREADY_REGISTERED);
        NapiUtil::ThrowErrorMsgWithIntCode(env, NapiError::ERR_LOG_MANAGER_ALREADY_REGISTERED);
        return nullptr;
    }
    if (!logMgr->RegisterEnvCleanupHook(env, logMgr)) {
        if (!AppEventExternalLogManager::GetInstance().UnregisterCallback(logMgr)) {
            HILOG_ERROR(LOG_CORE, "failed to unregister external log callback.");
        }
        stat.SetErrorCode(REG_LOG_MGR_RETCODE_UNKNOWN);
        NapiUtil::ThrowError(env, NapiError::ERR_PARAM, "Failed to register external log manager.");
        return nullptr;
    }
    return NapiUtil::CreateUndefined(env);
}
 
static napi_value IsExternalLogManagerRegistered(napi_env env, napi_callback_info info)
{
    ApiCallScopedStat stat("isExternalLogManagerRegistered", ApiType::NAPI);
    bool isRegistered = AppEventExternalLogManager::GetInstance().IsRegistered();
    napi_value result = nullptr;
    napi_get_boolean(env, isRegistered, &result);
    return result;
}

EXTERN_C_START
static napi_value Init(napi_env env, napi_value exports)
{
    napi_property_descriptor desc[] = {
        DECLARE_NAPI_FUNCTION("addProcessor", AddProcessor),
        DECLARE_NAPI_FUNCTION("removeProcessor", RemoveProcessor),
        DECLARE_NAPI_FUNCTION("addProcessorFromConfig", AddProcessorFromConfig),
        DECLARE_NAPI_FUNCTION("setUserId", SetUserId),
        DECLARE_NAPI_FUNCTION("getUserId", GetUserId),
        DECLARE_NAPI_FUNCTION("setUserProperty", SetUserProperty),
        DECLARE_NAPI_FUNCTION("getUserProperty", GetUserProperty),
        DECLARE_NAPI_FUNCTION("write", Write),
        DECLARE_NAPI_FUNCTION("configure", Configure),
        DECLARE_NAPI_FUNCTION("clearData", ClearData),
        DECLARE_NAPI_FUNCTION("addWatcher", AddWatcher),
        DECLARE_NAPI_FUNCTION("removeWatcher", RemoveWatcher),
        DECLARE_NAPI_FUNCTION("setEventParam", SetEventParam),
        DECLARE_NAPI_FUNCTION("setEventConfig", SetEventConfig),
        DECLARE_NAPI_FUNCTION("configEventPolicy", ConfigEventPolicy),
        DECLARE_NAPI_FUNCTION("registerExternalLogManager", RegisterExternalLogManager),
        DECLARE_NAPI_FUNCTION("isExternalLogManagerRegistered", IsExternalLogManagerRegistered)
    };
    NAPI_CALL(env, napi_define_properties(env, exports, sizeof(desc) / sizeof(napi_property_descriptor), desc));
    NapiHiAppEventInit::InitNapiClassV9(env, exports);
    NapiAppEventHolder::NapiExport(env, exports);
    NapiExternalLogWrapper::NapiExport(env, exports);
    NapiExternalLogContainer::NapiExport(env, exports);
    return exports;
}
EXTERN_C_END

static napi_module g_module_v9 = {
    .nm_version = 1,
    .nm_flags = 0,
    .nm_filename = nullptr,
    .nm_register_func = Init,
    .nm_modname = "hiviewdfx.hiAppEvent",
    .nm_priv = ((void *)0),
    .reserved = {0}
};

extern "C" __attribute__((constructor)) void RegisterModule(void)
{
    napi_module_register(&g_module_v9);
}
