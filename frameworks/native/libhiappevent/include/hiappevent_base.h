/*
 * Copyright (c) 2021-2026 Huawei Device Co., Ltd.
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

#ifndef HI_APP_EVENT_BASE_H
#define HI_APP_EVENT_BASE_H

#include <cstdint>
#include <list>
#include <memory>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

namespace OHOS {
namespace HiviewDFX {
/**
 * HiAppEvent write app event error code
 */
namespace ErrorCode {
const int HIAPPEVENT_VERIFY_SUCCESSFUL = 0;
const int ERROR_INVALID_EVENT_NAME = -1;
const int ERROR_INVALID_PARAM_TYPE_JS = -2;
const int ERROR_INVALID_PARAM_NUM_JS = -3;
const int ERROR_INVALID_EVENT_DOMAIN = -4;
const int ERROR_INVALID_WATCHER = -5;
const int ERROR_WATCHER_NOT_ADDED = -6;
const int ERROR_INVALID_PROCESSOR = -7;
const int ERROR_PROCESSOR_NOT_ADDED = -8;
const int ERROR_INVALID_PARAM_VALUE = -9;
const int ERROR_EVENT_CONFIG_IS_NULL = -10;
const int ERROR_INVALID_PARAM_NAME = 1;
const int ERROR_INVALID_PARAM_KEY_TYPE = 2;
const int ERROR_INVALID_PARAM_VALUE_TYPE = 3;
const int ERROR_INVALID_PARAM_VALUE_LENGTH = 4;
const int ERROR_INVALID_PARAM_NUM = 5;
const int ERROR_INVALID_LIST_PARAM_SIZE = 6;
const int ERROR_INVALID_LIST_PARAM_TYPE = 7;
const int ERROR_DUPLICATE_PARAM = 8;
const int ERROR_INVALID_CUSTOM_PARAM_NUM = 9;
const int ERROR_HIAPPEVENT_DISABLE = -99;
const int ERROR_UNKNOWN = -100;
const int ERROR_NOT_APP = -200;
} // namespace ErrorCode

/**
 * HiAppEvent js error code
 */
namespace JsErrorCode {
constexpr int ERR_OK = 0;
// common api error
constexpr int ERR_PARAM = 401;

// business error of write function
constexpr int ERR_DISABLE = 11100001;
constexpr int ERR_INVALID_DOMAIN = 11101001;
constexpr int ERR_INVALID_NAME = 11101002;
constexpr int ERR_INVALID_PARAM_NUM = 11101003;
constexpr int ERR_INVALID_STR_LEN = 11101004;
constexpr int ERR_INVALID_KEY = 11101005;
constexpr int ERR_INVALID_ARR_LEN = 11101006;
constexpr int ERR_INVALID_CUSTOM_PARAM_NUM = 11101007;

// business error of addWatcher function
constexpr int ERR_INVALID_WATCHER_NAME = 11102001;
constexpr int ERR_INVALID_FILTER_DOMAIN = 11102002;
constexpr int ERR_INVALID_COND_ROW = 11102003;
constexpr int ERR_INVALID_COND_SIZE = 11102004;
constexpr int ERR_INVALID_COND_TIMEOUT = 11102005;

// business error of configure function
constexpr int ERR_INVALID_MAX_STORAGE = 11103001;

// business error of AppEventPackageHolder.setSize function
constexpr int ERR_INVALID_SIZE = 11104001;

// business error for incorrect parameter length or format
constexpr int ERR_INVALID_PARAM_VALUE = 11105001;

// business error of registerExternalLogManager function
constexpr int ERR_LOG_MANAGER_ALREADY_REGISTERED = 11106001;
} // namespace JsErrorCode

/**
 * HiLog hiappevent domain code
 */
const unsigned int HIAPPEVENT_DOMAIN = 0xD002D07;

enum AppEventParamType {
    EMPTY = 0,
    BOOL = 1,
    CHAR = 2,
    SHORT = 3,
    INTEGER = 4,
    LONGLONG = 5,
    FLOAT = 6,
    DOUBLE = 7,
    STRING = 8,
    BVECTOR = 9,
    CVECTOR = 10,
    SHVECTOR = 11,
    IVECTOR = 12,
    LLVECTOR = 13,
    FVECTOR = 14,
    DVECTOR = 15,
    STRVECTOR = 16
};

using AppEventParamValue = std::variant<
    std::monostate,          // EMPTY
    bool,                    // BOOL
    char,                    // CHAR
    int16_t,                 // SHORT
    int,                     // INTEGER
    int64_t,                 // LONGLONG
    float,                   // FLOAT
    double,                  // DOUBLE
    std::string,             // STRING
    std::vector<bool>,       // BVECTOR
    std::vector<char>,       // CVECTOR
    std::vector<int16_t>,    // SHVECTOR
    std::vector<int>,        // IVECTOR
    std::vector<int64_t>,    // LLVECTOR
    std::vector<float>,      // FVECTOR
    std::vector<double>,     // DVECTOR
    std::vector<std::string> // STRVECTOR
>;

struct AppEventParam {
    std::string name;
    AppEventParamValue value;

    AppEventParam(std::string n, AppEventParamValue v);
    AppEventParam(const AppEventParam& param);
    ~AppEventParam();
};
using AppEventParam = struct AppEventParam;

struct CustomEventParam {
    std::string key;
    std::string value;
    int type = 0;
};
using CustomEventParam = struct CustomEventParam;

struct FileItem {
    std::string file;
    bool isUsed = false;
};
using FileItem = struct FileItem;
struct ExternalLogManager {
    std::vector<FileItem> externalLogs;
    std::vector<std::vector<FileItem>> linkExternalLogs;
};
using ExternalLogManager = struct ExternalLogManager;

struct ExternalLogWrapperInfo {
    std::string filePath;
    int64_t generationTime = 0;
    int64_t sizeInKb = 0;
    std::string sysEvent;
};
using ExternalLogWrapperInfo = struct ExternalLogWrapperInfo;

class AppEventPack {
public:
    AppEventPack() = default;
    AppEventPack(const std::string& name, int type);
    AppEventPack(const std::string& domain, const std::string& name, int type = 0);
    ~AppEventPack() {}

public:
    void AddParam(const std::string& key);
    void AddParam(const std::string& key, bool b);
    void AddParam(const std::string& key, int8_t num);
    void AddParam(const std::string& key, char c);
    void AddParam(const std::string& key, int16_t s);
    void AddParam(const std::string& key, int i);
    void AddParam(const std::string& key, int64_t ll);
    void AddParam(const std::string& key, float f);
    void AddParam(const std::string& key, double d);
    void AddParam(const std::string& key, const char *s);
    void AddParam(const std::string& key, const std::string& s);
    void AddParam(const std::string& key, const std::vector<bool>& bs);
    void AddParam(const std::string& key, const std::vector<int8_t>& bs);
    void AddParam(const std::string& key, const std::vector<char>& cs);
    void AddParam(const std::string& key, const std::vector<int16_t>& shs);
    void AddParam(const std::string& key, const std::vector<int>& is);
    void AddParam(const std::string& key, const std::vector<int64_t>& lls);
    void AddParam(const std::string& key, const std::vector<float>& fs);
    void AddParam(const std::string& key, const std::vector<double>& ds);
    void AddParam(const std::string& key, const std::vector<const char*>& cps);
    void AddParam(const std::string& key, const std::vector<std::string>& strs);
    /*
     * Adds custom params to the event params text. Each key and value in customParams must be
     * JSON-escape compliant: the key must be a valid JSON member name (no unescaped quotes or
     * backslashes), and the value must be an already-escaped JSON value fragment (e.g. read from
     * the param_value column); both are spliced into the JSON text without further escaping.
     */
    void AddCustomParams(const std::unordered_map<std::string, std::string>& customParams);

    int64_t GetSeq() const;
    std::string GetDomain() const;
    std::string GetName() const;
    int GetType() const;
    uint64_t GetTime() const;
    std::string GetTimeZone() const;
    int GetPid() const;
    int GetTid() const;
    int64_t GetTraceId() const;
    int64_t GetSpanId() const;
    int64_t GetPspanId() const;
    int GetTraceFlag() const;
    std::string GetEventStr() const;
    /*
     * Returns a JSON object text whose string values have already been JSON-escaped;
     * consumers must parse it as JSON and must not escape it again
     */
    std::string GetParamStr() const;
    std::string GetRunningId() const;
    std::list<AppEventParam> GetBaseParams() const;
    void GetCustomParams(std::vector<CustomEventParam>& customParams) const;
    ExternalLogManager GetExternalLogManager() const;

    void SetSeq(int64_t seq);
    void SetDomain(const std::string& domain);
    void SetName(const std::string& name);
    void SetType(int type);
    void SetTime(uint64_t time);
    void SetTimeZone(const std::string& timeZone);
    void SetPid(int pid);
    void SetTid(int tid);
    void SetTraceId(int64_t traceId);
    void SetSpanId(int64_t spanId);
    void SetPspanId(int64_t pspanId);
    void SetTraceFlag(int traceFlag);
    void SetRunningId(const std::string& runningId);
    void SetBaseParams(const std::list<AppEventParam>& baseParams);
    /*
     * Sets the params text. The paramStr must be an escaped JSON object text, e.g. the value
     * read from the params column, or the output of a JSON writer (whose values are escaped).
     */
    void SetParamStr(const std::string& paramStr);
    void SetExternalLogManager(const ExternalLogManager& externalLogManager);

    friend int VerifyAppEvent(std::shared_ptr<AppEventPack> appEventPack);
    friend int VerifyCustomEventParams(std::shared_ptr<AppEventPack> event);

private:
    void InitTime();
    void InitTimeZone();
    void InitProcessInfo();
    void InitTraceInfo();
    void InitRunningId();
    void AddBaseInfoToJsonString(std::stringstream& jsonStr) const;
    void AddTraceInfoToJsonString(std::stringstream& jsonStr) const;
    void AddParamsInfoToJsonString(std::stringstream& jsonStr) const;
    void AddParamsToJsonString(std::stringstream& jsonStr) const;

private:
    int64_t seq_ = 0;
    std::string domain_;
    std::string name_;
    int type_ = 0;
    uint64_t time_ = 0;
    std::string timeZone_;
    int pid_ = 0;
    int tid_ = 0;
    int64_t traceId_ = 0;
    int64_t spanId_ = 0;
    int64_t pspanId_ = 0;
    int traceFlag_ = 0;
    std::string runningId_;
    /*
     * Base params of the event. STRING/STRVECTOR values that have passed VerifyAppEvent are
     * JSON-escaped in place by the verify layer (EscapeStringValue); serialization splices
     * them directly into the JSON text without escaping again.
     */
    std::list<AppEventParam> baseParams_;
    // JSON-escaped params text; non-empty if serialized from baseParams_ or set from the db
    std::string paramStr_;
    ExternalLogManager externalLogManager_;
};
} // namespace HiviewDFX
} // namespace OHOS
#endif // HI_APP_EVENT_BASE_H
