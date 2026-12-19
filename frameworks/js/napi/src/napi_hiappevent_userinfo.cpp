/*
 * Copyright (c) 2023-2026 Huawei Device Co., Ltd.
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
#include "napi_hiappevent_userinfo.h"

#include <map>
#include <string>

#include "hiappevent_base.h"
#include "hiappevent_facade.h"
#include "hilog/log.h"
#include "napi_error.h"
#include "napi_util.h"

#undef LOG_DOMAIN
#define LOG_DOMAIN 0xD002D07

#undef LOG_TAG
#define LOG_TAG "NapiUserInfo"
using namespace OHOS::HiviewDFX::HiAppEvent;
namespace OHOS {
namespace HiviewDFX {
namespace NapiHiAppEventUserInfo {
namespace {
bool IsStringEmptyOrNull(const napi_env env, const napi_value name)
{
    napi_valuetype napiType = NapiUtil::GetType(env, name);
    if (napiType == napi_null) {
        return true;
    }
    if (napiType != napi_string) {
        return false;
    }
    std::string strName = NapiUtil::GetString(env, name);
    return strName.empty();
}

bool IsValidNameParam(const napi_env env, const napi_value name)
{
    napi_valuetype type = NapiUtil::GetType(env, name);
    if (type == napi_null || type == napi_undefined) {
        NapiUtil::ThrowError(env, NapiError::ERR_PARAM, NapiUtil::CreateParamRequiredErrMsg(0));
        return false;
    }
    if (!NapiUtil::IsString(env, name)) {
        NapiUtil::ThrowError(env, NapiError::ERR_PARAM,
            NapiUtil::CreateParamTypeErrMsg(0, "string", NapiUtil::GetTypeName(type)));
        return false;
    }
    return true;
}

bool IsValidValueParam(const napi_env env, const napi_value value)
{
    if (NapiUtil::GetType(env, value) == napi_undefined) {
        NapiUtil::ThrowError(env, NapiError::ERR_PARAM, NapiUtil::CreateParamRequiredErrMsg(1));
        return false;
    }
    if (!NapiUtil::IsString(env, value)) {
        NapiUtil::ThrowError(env, NapiError::ERR_PARAM, NapiUtil::CreateParamTypeErrMsg(1, "string",
            NapiUtil::GetTypeName(env, value)));
        return false;
    }
    return true;
}
}

bool SetUserId(const napi_env env, const napi_value name, const napi_value userId)
{
    if (!IsValidNameParam(env, name)) {
        return false;
    }
    std::string strName = NapiUtil::GetString(env, name);
    if (!AppEventVerifyFacade::VerifyIsValidUserIdName(strName)) {
        HILOG_WARN(LOG_CORE, "Parameter error. The name parameter is invalid.");
        NapiUtil::ThrowError(env, NapiError::ERR_PARAM, "Parameter error. The name parameter is invalid.");
        return false;
    }
    if (IsStringEmptyOrNull(env, userId)) {
        if (AppEventUserInfoFacade::RemoveUserId(strName) != 0) {
            HILOG_ERROR(LOG_CORE, "failed to remove userId");
            return false;
        }
        return true;
    }
    if (!IsValidValueParam(env, userId)) {
        return false;
    }
    std::string strUserId = NapiUtil::GetString(env, userId);
    if (!AppEventVerifyFacade::VerifyIsValidUserIdValue(strUserId)) {
        HILOG_WARN(LOG_CORE, "Parameter error. The value parameter is invalid.");
        NapiUtil::ThrowError(env, NapiError::ERR_PARAM, "Parameter error. The value parameter is invalid.");
        return false;
    }
    if (AppEventUserInfoFacade::SetUserId(strName, strUserId) != 0) {
        HILOG_ERROR(LOG_CORE, "failed to set userId");
        return false;
    }
    return true;
}

bool GetUserId(const napi_env env, const napi_value name, napi_value& out)
{
    if (!IsValidNameParam(env, name)) {
        return false;
    }
    std::string strName = NapiUtil::GetString(env, name);
    if (!AppEventVerifyFacade::VerifyIsValidUserIdName(strName)) {
        HILOG_WARN(LOG_CORE, "Parameter error. The name parameter is invalid.");
        NapiUtil::ThrowError(env, NapiError::ERR_PARAM, "Parameter error. The name parameter is invalid.");
        return false;
    }
    std::string strUserId;
    if (AppEventUserInfoFacade::GetUserId(strName, strUserId) != 0) {
        HILOG_ERROR(LOG_CORE, "failed to get userId");
        return false;
    }
    out = NapiUtil::CreateString(env, strUserId);
    if (out == nullptr) {
        HILOG_ERROR(LOG_CORE, "failed to create napi string for userId");
        return false;
    }
    return true;
}

bool SetUserProperty(const napi_env env, const napi_value name, const napi_value userProperty)
{
    if (!IsValidNameParam(env, name)) {
        return false;
    }
    std::string strName = NapiUtil::GetString(env, name);
    if (!AppEventVerifyFacade::VerifyIsValidUserPropName(strName)) {
        HILOG_WARN(LOG_CORE, "Parameter error. The name parameter is invalid.");
        NapiUtil::ThrowError(env, NapiError::ERR_PARAM, "Parameter error. The name parameter is invalid.");
        return false;
    }
    if (IsStringEmptyOrNull(env, userProperty)) {
        if (AppEventUserInfoFacade::RemoveUserProperty(strName) != 0) {
            HILOG_ERROR(LOG_CORE, "failed to remove user property");
            return false;
        }
        return true;
    }
    if (!IsValidValueParam(env, userProperty)) {
        return false;
    }
    std::string strUserProperty = NapiUtil::GetString(env, userProperty);
    if (!AppEventVerifyFacade::VerifyIsValidUserPropValue(strUserProperty)) {
        HILOG_WARN(LOG_CORE, "Parameter error. The value parameter is invalid.");
        NapiUtil::ThrowError(env, NapiError::ERR_PARAM, "Parameter error. The value parameter is invalid.");
        return false;
    }
    if (AppEventUserInfoFacade::SetUserProperty(strName, strUserProperty) != 0) {
        HILOG_ERROR(LOG_CORE, "failed to set user property");
        return false;
    }
    return true;
}

bool GetUserProperty(const napi_env env, const napi_value name, napi_value& out)
{
    if (!IsValidNameParam(env, name)) {
        return false;
    }
    std::string strName = NapiUtil::GetString(env, name);
    if (!AppEventVerifyFacade::VerifyIsValidUserPropName(strName)) {
        HILOG_WARN(LOG_CORE, "Parameter error. The name parameter is invalid.");
        NapiUtil::ThrowError(env, NapiError::ERR_PARAM, "Parameter error. The name parameter is invalid.");
        return false;
    }
    std::string strUserProperty;
    if (AppEventUserInfoFacade::GetUserProperty(strName, strUserProperty) != 0) {
        HILOG_ERROR(LOG_CORE, "failed to get user property");
        return false;
    }
    out = NapiUtil::CreateString(env, strUserProperty);
    if (out == nullptr) {
        HILOG_ERROR(LOG_CORE, "failed to create napi string for userProperty");
        return false;
    }
    return true;
}
} // namespace NapiHiAppEventUserInfo
} // namespace HiviewDFX
} // namespace OHOS
