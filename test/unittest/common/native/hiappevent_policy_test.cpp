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
#include <cstring>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "application_context.h"
#include "event_policy_mgr.h"
#define private public
#include "event_policy_utils.h"
#undef private
#include "file_util.h"
#include "hiappevent_base.h"
#include "perf_monitor_adapter.h"

using namespace testing::ext;
using namespace OHOS::HiviewDFX;
using namespace OHOS::AbilityRuntime;

extern "C" {
void* RealDlopen(const char* filename, int flags) asm("__real_dlopen");
void* RealDlsym(void* handle, const char* symbol) asm("__real_dlsym");
}

namespace {
constexpr const char* PERF_MONITOR_LIB_NAME = "libperfmonitor.z.so";
constexpr const char* SCROLL_JANK_THRESHOLD_SYM = "DFX_SetScrollJankThreshold";
char g_perfMonitorMockHandle = 0;

void MockSetScrollJankThreshold(int32_t threshold)
{
    OHOS::HiviewDFX::PerfMonitorAdapter::GetInstance().SetScrollJankThreshold(threshold);
}
}

extern "C" void* WrapDlopen(const char* filename, int flags) asm("__wrap_dlopen");
extern "C" void* WrapDlopen(const char* filename, int flags)
{
    if (filename != nullptr && std::strcmp(filename, PERF_MONITOR_LIB_NAME) == 0) {
        return &g_perfMonitorMockHandle;
    }
    return RealDlopen(filename, flags);
}

extern "C" void* WrapDlsym(void* handle, const char* symbol) asm("__wrap_dlsym");
extern "C" void* WrapDlsym(void* handle, const char* symbol)
{
    if (handle == &g_perfMonitorMockHandle && symbol != nullptr &&
        std::strcmp(symbol, SCROLL_JANK_THRESHOLD_SYM) == 0) {
        return reinterpret_cast<void*>(&MockSetScrollJankThreshold);
    }
    return RealDlsym(handle, symbol);
}

namespace OHOS {
namespace {
const std::string TEST_DIR = "/data/test/policy";
const std::string XATTR_NAME = "user.appevent";
std::shared_ptr<OHOS::AbilityRuntime::ApplicationContext> g_applicationContext = nullptr;

class ApplicationContextMock : public ApplicationContext {
public:
    MOCK_METHOD0(GetCacheDir, std::string());
    MOCK_METHOD0(GetFilesDir, std::string());
};
}

namespace AbilityRuntime {
std::shared_ptr<ApplicationContext> Context::GetApplicationContext()
{
    return g_applicationContext;
}
}  // namespace AbilityRuntime

void SetTestContext()
{
    ApplicationContextMock* contextMock = new ApplicationContextMock();
    ASSERT_NE(contextMock, nullptr);
    EXPECT_CALL(*contextMock, GetCacheDir())
        .WillRepeatedly(::testing::Return(TEST_DIR));
    EXPECT_CALL(*contextMock, GetFilesDir())
        .WillRepeatedly(::testing::Return(TEST_DIR));
    g_applicationContext.reset(contextMock);
}

class HiAppEventPolicyTest : public testing::Test {
public:
    void SetUp();
    void TearDown();
};

void HiAppEventPolicyTest::SetUp()
{
    (void)FileUtil::ForceCreateDirectory(TEST_DIR);
    EventPolicyUtils::GetInstance().runningId_ = "123456";
}

void HiAppEventPolicyTest::TearDown()
{
    g_applicationContext = nullptr;
    (void)FileUtil::ForceRemoveDirectory(TEST_DIR);
}
 
/**
 * @tc.name: HiAppEventPolicyTest001
 * @tc.desc: test the SetEventPolicy func when folder is invalid.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest001, TestSize.Level0)
{
    std::map<std::string, std::string> configMap = {{"pageSwitchLogEnable", "true"}};
    int result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::ERROR_UNKNOWN);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("appFreezePolicy", configMap);
    EXPECT_EQ(result, ErrorCode::ERROR_UNKNOWN);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::ERROR_UNKNOWN);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("addressSanitizerPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::ERROR_UNKNOWN);
}

/**
 * @tc.name: HiAppEventPolicyTest002
 * @tc.desc: test the SetEventPolicy func when folder is ok.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest002, TestSize.Level0)
{
    SetTestContext();

    std::map<std::string, std::string> configMap = {{"pageSwitchLogEnable", "true"}};
    int result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("appFreezePolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("addressSanitizerPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
}

/**
 * @tc.name: HiAppEventPolicyTest003_1
 * @tc.desc: test the SetEventPolicy func for appCrash with pageSwitchLogEnable.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest003_1, TestSize.Level0)
{
    SetTestContext();

    bool status = EventPolicyMgr::GetInstance().GetEventPageSwitchStatus("APP_CRASH");
    EXPECT_FALSE(status);
    int result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"pageSwitchLogEnable", "true"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    status = EventPolicyMgr::GetInstance().GetEventPageSwitchStatus("APP_CRASH");
    EXPECT_TRUE(status);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"pageSwitchLogEnable", "false"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    status = EventPolicyMgr::GetInstance().GetEventPageSwitchStatus("APP_CRASH");
    EXPECT_FALSE(status);
    status = EventPolicyMgr::GetInstance().GetEventPageSwitchStatus("invalidParams");
    EXPECT_FALSE(status);
}

/**
 * @tc.name: HiAppEventPolicyTest003_2
 * @tc.desc: test the SetEventPolicy func for appCrash with valid crash log config.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest003_2, TestSize.Level0)
{
    SetTestContext();
    int result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"extendPcLrPrinting", "true"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"logFileCutoffSzBytes", "1024"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"simplifyVmaPrinting", "true"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"collectMinidump", "true"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);

    result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"extend_pc_lr_printing", "true"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"log_file_cutoff_sz_bytes", "1024"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"simplify_vma_printing", "true"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"merge_cppcrash_app_log", "true"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"collect_minidump", "true"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
}

/**
 * @tc.name: HiAppEventPolicyTest003_3
 * @tc.desc: test the SetEventPolicy func for appCrash with invalid crash log config.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest003_3, TestSize.Level0)
{
    SetTestContext();
    int result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"extendPcLrPrinting", "!@#$"}});
    EXPECT_EQ(result, ErrorCode::ERROR_INVALID_PARAM_VALUE);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"logFileCutoffSzBytes", "!@#$"}});
    EXPECT_EQ(result, ErrorCode::ERROR_INVALID_PARAM_VALUE);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"simplifyVmaPrinting", "!@#$"}});
    EXPECT_EQ(result, ErrorCode::ERROR_INVALID_PARAM_VALUE);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"collectMinidump", "!@#$"}});
    EXPECT_EQ(result, ErrorCode::ERROR_INVALID_PARAM_VALUE);

    result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"extend_pc_lr_printing", "!@#$"}});
    EXPECT_EQ(result, ErrorCode::ERROR_INVALID_PARAM_VALUE);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"log_file_cutoff_sz_bytes", "!@#$"}});
    EXPECT_EQ(result, ErrorCode::ERROR_INVALID_PARAM_VALUE);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"simplify_vma_printing", "!@#$"}});
    EXPECT_EQ(result, ErrorCode::ERROR_INVALID_PARAM_VALUE);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"merge_cppcrash_app_log", "!@#$"}});
    EXPECT_EQ(result, ErrorCode::ERROR_INVALID_PARAM_VALUE);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"collect_minidump", "!@#$"}});
    EXPECT_EQ(result, ErrorCode::ERROR_INVALID_PARAM_VALUE);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"testKey", "!@#$"}});
    EXPECT_EQ(result, ErrorCode::ERROR_INVALID_PARAM_VALUE);
}

/**
 * @tc.name: HiAppEventPolicyTest003_4
 * @tc.desc: test the SetEventPolicy func for appCrash with specifications.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest003_4, TestSize.Level0)
{
    std::map<std::string, std::string> configMap = {{"pageSwitchLogEnable", "true"}, {"extendPcLrPrinting", "true"}};
    int result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::ERROR_UNKNOWN);

    SetTestContext();

    result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);

    configMap = {{"pageSwitchLogEnable", "true"}, {"extendPcLrPrinting", "!@#$"}};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::ERROR_INVALID_PARAM_VALUE);

    configMap = {{"extendPcLrPrinting", "!@#$"}, {"logFileCutoffSzBytes", "1024"}, {"simplifyVmaPrinting", "true"},
                 {"collectMinidump", "false"}};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    configMap = {{"extendPcLrPrinting", "!@#$"}, {"logFileCutoffSzBytes", "!@#$"}, {"simplifyVmaPrinting", "!@#$"},
                 {"collectMinidump", "!@#$"}};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::ERROR_INVALID_PARAM_VALUE);
    configMap = {};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
}

/**
 * @tc.name: HiAppEventPolicyTest003_5
 * @tc.desc: test the SetEventPolicy func for appCrash with publishOnNextLaunch.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest003_5, TestSize.Level0)
{
    SetTestContext();

    bool status = EventPolicyMgr::GetInstance().GetPublishOnNextLaunchStatus();
    EXPECT_FALSE(status);

    int result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"publishOnNextLaunch", "true"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    status = EventPolicyMgr::GetInstance().GetPublishOnNextLaunchStatus();
    EXPECT_TRUE(status);

    result = EventPolicyMgr::GetInstance().SetEventPolicy("APP_CRASH", {{"publish_on_next_launch", "false"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    status = EventPolicyMgr::GetInstance().GetPublishOnNextLaunchStatus();
    EXPECT_FALSE(status);

    result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"publishOnNextLaunch", "!@#$"}});
    EXPECT_EQ(result, ErrorCode::ERROR_UNKNOWN);
}

/**
 * @tc.name: HiAppEventPolicyTest004
 * @tc.desc: test the SetEventPolicy func for appFreeze with pageSwitchLogEnable.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest004, TestSize.Level0)
{
    SetTestContext();

    bool status = EventPolicyMgr::GetInstance().GetEventPageSwitchStatus("APP_FREEZE");
    EXPECT_FALSE(status);
    int result = EventPolicyMgr::GetInstance().SetEventPolicy("appFreezePolicy", {{"pageSwitchLogEnable", "true"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    status = EventPolicyMgr::GetInstance().GetEventPageSwitchStatus("APP_FREEZE");
    EXPECT_TRUE(status);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("appFreezePolicy", {{"pageSwitchLogEnable", "false"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    status = EventPolicyMgr::GetInstance().GetEventPageSwitchStatus("APP_FREEZE");
    EXPECT_FALSE(status);
}

/**
 * @tc.name: HiAppEventPolicyTest005_1
 * @tc.desc: test the SetEventPolicy func for resourceOverlimit with pageSwitchLogEnable.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest005_1, TestSize.Level0)
{
    SetTestContext();

    bool status = EventPolicyMgr::GetInstance().GetEventPageSwitchStatus("RESOURCE_OVERLIMIT");
    EXPECT_FALSE(status);
    int result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy",
        {{"pageSwitchLogEnable", "true"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    status = EventPolicyMgr::GetInstance().GetEventPageSwitchStatus("RESOURCE_OVERLIMIT");
    EXPECT_TRUE(status);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy",
        {{"pageSwitchLogEnable", "false"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    status = EventPolicyMgr::GetInstance().GetEventPageSwitchStatus("RESOURCE_OVERLIMIT");
    EXPECT_FALSE(status);
}

/**
 * @tc.name: HiAppEventPolicyTest005_2
 * @tc.desc: test the SetEventPolicy func for resourceOverlimit with jsHeapLogtype.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest005_2, TestSize.Level0)
{
    int result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", {{"jsHeapLogtype", "event"}});
    EXPECT_EQ(result, ErrorCode::ERROR_UNKNOWN);

    SetTestContext();

    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", {{"jsHeapLogtype", "event"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", {{"js_heap_logtype", "event"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy",
        {{"jsHeapLogtype", "event_rawheap"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy",
        {{"js_heap_logtype", "event_rawheap"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);

    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", {{"invalid", "event"}});
    EXPECT_EQ(result, ErrorCode::ERROR_UNKNOWN);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", {{"invalid", "event_rawheap"}});
    EXPECT_EQ(result, ErrorCode::ERROR_UNKNOWN);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", {{"invalid", "invalid too"}});
    EXPECT_EQ(result, ErrorCode::ERROR_UNKNOWN);

    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", {{"jsHeapLogtype", "invalid"}});
    EXPECT_EQ(result, ErrorCode::ERROR_UNKNOWN);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", {{"js_heap_logtype", "invalid"}});
    EXPECT_EQ(result, ErrorCode::ERROR_UNKNOWN);
}

/**
 * @tc.name: HiAppEventPolicyTest005_3
 * @tc.desc: test the SetEventPolicy func for resourceOverlimit with specifications.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest005_3, TestSize.Level0)
{
    SetTestContext();

    std::map<std::string, std::string> configMap = {{"pageSwitchLogEnable", "true"}, {"jsHeapLogtype", "event"}};
    int result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);

    configMap = {{"pageSwitchLogEnable123", "true"}, {"jsHeapLogtype", "event"}};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    
    configMap = {{"pageSwitchLogEnable", "true"}, {"jsHeapLogtype", "true"}};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::ERROR_UNKNOWN);

    configMap = {};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
}

/**
 * @tc.name: HiAppEventPolicyTest005_4
 * @tc.desc: test the SetEventPolicy func for resourceOverlimit with useRefinedLogFileName.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest005_4, TestSize.Level0)
{
    SetTestContext();

    std::map<std::string, std::string> configMap = {{"useRefinedLogFileName", "true"}};
    int result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);

    configMap = {{"useRefinedLogFileName", "false"}};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);

    configMap = {
        {"pageSwitchLogEnable", "true"}, {"jsHeapLogtype", "event"}, {"useRefinedLogFileName", "true"}};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
}

/**
 * @tc.name: HiAppEventPolicyTest005_5
 * @tc.desc: test the SetEventPolicy func for resourceOverlimit with v8/jsvm heap log enable.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest005_5, TestSize.Level0)
{
    SetTestContext();

    std::map<std::string, std::string> configMap = {
        {"jsHeapLogtype", "event"}, {"v8HeapLogEnable", "true"}, {"jsvmHeapLogEnable", "true"}};
    int result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);

    configMap = {{"js_heap_logtype", "event_rawheap"}, {"v8HeapLogEnable", "false"},
        {"jsvmHeapLogEnable", "false"}};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);

    configMap = {{"jsHeapLogtype", "event"}, {"v8HeapLogEnable", "true"}};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);

    configMap = {{"v8HeapLogEnable", "true"}, {"jsvmHeapLogEnable", "true"}};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);

    configMap = {{"jsHeapLogtype", "event"}, {"v8HeapLogEnable", "invalid"}, {"jsvmHeapLogEnable", "true"}};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
}

/**
 * @tc.name: HiAppEventPolicyTest005_6
 * @tc.desc: test v8/jsvm heap log enable with various value conversions and key combinations.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest005_6, TestSize.Level0)
{
    SetTestContext();

    std::map<std::string, std::string> configMap = {
        {"jsHeapLogtype", "event_rawheap"}, {"v8HeapLogEnable", "true"}};
    int result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);

    configMap = {{"jsHeapLogtype", "event_rawheap"}, {"v8HeapLogEnable", "false"}};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);

    configMap = {{"jsHeapLogtype", "event_rawheap"}, {"v8HeapLogEnable", ""}};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);

    configMap = {{"jsHeapLogtype", "event_rawheap"}, {"v8HeapLogEnable", "TRUE"}};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);

    configMap = {{"jsHeapLogtype", "event_rawheap"}, {"v8HeapLogEnable", "1"}};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);

    configMap = {{"jsHeapLogtype", "event_rawheap"}, {"jsvmHeapLogEnable", "true"}};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);

    configMap = {{"jsHeapLogtype", "event_rawheap"}, {"jsvmHeapLogEnable", "false"}};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);

    configMap = {{"jsHeapLogtype", "event_rawheap"}, {"jsvmHeapLogEnable", ""}};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);

    configMap = {{"jsHeapLogtype", "event_rawheap"}, {"jsvmHeapLogEnable", "invalid_value"}};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
}

/**
 * @tc.name: HiAppEventPolicyTest005_7
 * @tc.desc: test v8/jsvm heap log enable combined with pageSwitchLogEnable and useRefinedLogFileName.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest005_7, TestSize.Level0)
{
    SetTestContext();

    std::map<std::string, std::string> configMap = {
        {"pageSwitchLogEnable", "true"}, {"jsHeapLogtype", "event_rawheap"},
        {"v8HeapLogEnable", "true"}, {"jsvmHeapLogEnable", "true"}};
    int result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);

    configMap = {
        {"pageSwitchLogEnable", "true"}, {"jsHeapLogtype", "event_rawheap"},
        {"v8HeapLogEnable", "true"}, {"jsvmHeapLogEnable", "true"}, {"useRefinedLogFileName", "true"}};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);

    configMap = {
        {"pageSwitchLogEnable", "false"}, {"jsHeapLogtype", "event_rawheap"},
        {"v8HeapLogEnable", "false"}, {"jsvmHeapLogEnable", "false"}, {"useRefinedLogFileName", "false"}};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);

    configMap = {{"pageSwitchLogEnable", "true"}, {"v8HeapLogEnable", "true"}, {"jsvmHeapLogEnable", "true"}};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);

    configMap = {{"useRefinedLogFileName", "true"}, {"v8HeapLogEnable", "true"}, {"jsvmHeapLogEnable", "true"}};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
}

/**
 * @tc.name: HiAppEventPolicyTest005_8
 * @tc.desc: test v8/jsvm heap log enable with unknown keys, empty map, and no context.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest005_8, TestSize.Level0)
{
    SetTestContext();

    std::map<std::string, std::string> configMap = {
        {"jsHeapLogtype", "event_rawheap"}, {"v8HeapLogEnable", "true"},
        {"unknownKey", "value"}, {"jsvmHeapLogEnable", "true"}};
    int result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);

    configMap = {{"unknownKey1", "value1"}, {"unknownKey2", "value2"}};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::ERROR_UNKNOWN);

    configMap = {{"v8HeapLogEnable", "true"}, {"unknownKey", "value"}};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);

    configMap = {};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);

    g_applicationContext = nullptr;
    configMap = {{"jsHeapLogtype", "event_rawheap"}, {"v8HeapLogEnable", "true"}, {"jsvmHeapLogEnable", "true"}};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::ERROR_UNKNOWN);
}

/**
 * @tc.name: HiAppEventPolicyTest005_9
 * @tc.desc: test v8/jsvm heap log enable with invalid jsHeapLogtype value combinations.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest005_9, TestSize.Level0)
{
    SetTestContext();

    std::map<std::string, std::string> configMap = {
        {"jsHeapLogtype", "invalid"}, {"v8HeapLogEnable", "true"}, {"jsvmHeapLogEnable", "true"}};
    int result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::ERROR_UNKNOWN);

    configMap = {{"js_heap_logtype", "invalid"}, {"v8HeapLogEnable", "true"}, {"jsvmHeapLogEnable", "true"}};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::ERROR_UNKNOWN);

    configMap = {{"jsHeapLogtype", ""}, {"v8HeapLogEnable", "true"}, {"jsvmHeapLogEnable", "true"}};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::ERROR_UNKNOWN);

    configMap = {{"jsHeapLogtype", "event_rawheap"}, {"v8HeapLogEnable", "true"}, {"jsvmHeapLogEnable", "true"}};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);

    configMap = {{"js_heap_logtype", "event_rawheap"}, {"v8HeapLogEnable", "false"}, {"jsvmHeapLogEnable", "false"}};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
}

/**
 * @tc.name: HiAppEventPolicyTest006
 * @tc.desc: test the SetEventPolicy func for addressSanitizer with pageSwitchLogEnable.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest006, TestSize.Level0)
{
    SetTestContext();

    bool status = EventPolicyMgr::GetInstance().GetEventPageSwitchStatus("ADDRESS_SANITIZER");
    EXPECT_FALSE(status);
    int result = EventPolicyMgr::GetInstance().SetEventPolicy("addressSanitizerPolicy",
        {{"pageSwitchLogEnable", "true"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    status = EventPolicyMgr::GetInstance().GetEventPageSwitchStatus("ADDRESS_SANITIZER");
    EXPECT_TRUE(status);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("addressSanitizerPolicy", {{"pageSwitchLogEnable", "false"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    status = EventPolicyMgr::GetInstance().GetEventPageSwitchStatus("ADDRESS_SANITIZER");
    EXPECT_FALSE(status);
}

/**
 * @tc.name: HiAppEventPolicyTest007
 * @tc.desc: test the SetEventPolicy func for cpuUsageHigh.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest007, TestSize.Level0)
{
    SetTestContext();

    int result = EventPolicyMgr::GetInstance().SetEventPolicy("cpuUsageHighPolicy",
        {{"foregroundLoadThreshold", "11"}, {"backgroundLoadThreshold", "22"}, {"threadLoadThreshold", "33"},
        {"perfLogCaptureCount", "44"}, {"threadLoadInterval", "55"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
}

/**
 * @tc.name: HiAppEventPolicyTest008
 * @tc.desc: test the SetEventPolicy func for different event.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest008, TestSize.Level0)
{
    SetTestContext();

    bool status = EventPolicyMgr::GetInstance().GetEventPageSwitchStatus("APP_CRASH");
    EXPECT_FALSE(status);
    status = EventPolicyMgr::GetInstance().GetEventPageSwitchStatus("ADDRESS_SANITIZER");
    EXPECT_FALSE(status);
    int result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"pageSwitchLogEnable", "true"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    status = EventPolicyMgr::GetInstance().GetEventPageSwitchStatus("APP_CRASH");
    EXPECT_TRUE(status);
    status = EventPolicyMgr::GetInstance().GetEventPageSwitchStatus("ADDRESS_SANITIZER");
    EXPECT_FALSE(status);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"pageSwitchLogEnable", "false"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    status = EventPolicyMgr::GetInstance().GetEventPageSwitchStatus("APP_CRASH");
    EXPECT_FALSE(status);
    status = EventPolicyMgr::GetInstance().GetEventPageSwitchStatus("ADDRESS_SANITIZER");
    EXPECT_FALSE(status);
}

/**
 * @tc.name: HiAppEventPolicyTest009
 * @tc.desc: test the SetEventPolicy func with invalid event.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest009, TestSize.Level0)
{
    SetTestContext();

    int result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"pageSwitchLogEnable", "true"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("testPolicy", {{"pageSwitchLogEnable", "true"}});
    EXPECT_EQ(result, ErrorCode::ERROR_INVALID_PARAM_VALUE);
}

/**
 * @tc.name: HiAppEventPolicyTest010
 * @tc.desc: test the SetEventPolicy func with invalid params.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest010, TestSize.Level0)
{
    SetTestContext();

    int result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"invalidParam", "true"}});
    EXPECT_EQ(result, ErrorCode::ERROR_INVALID_PARAM_VALUE);
    std::map<uint8_t, uint32_t> configMap = {{0, 0}};
    result = EventPolicyMgr::GetInstance().SetEventPolicy("APP_CRASH", configMap);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
}

/**
 * @tc.name: HiAppEventPolicyTest011
 * @tc.desc: test the SetEventPolicy func with mainThreadJankPolicy.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest011, TestSize.Level0)
{
    SetTestContext();

    int result = EventPolicyMgr::GetInstance().SetEventPolicy("MAIN_THREAD_JANK_V2", {{"logType", "0"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("mainThreadJankPolicy", {{"logType", "2"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("MAIN_THREAD_JANK", {{"log_type", "0"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
}

/**
 * @tc.name: HiAppEventPolicyTest013
 * @tc.desc: test the GetEventPageSwitchStatus func with specifications.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest013, TestSize.Level0)
{
    SetTestContext();

    bool status = EventPolicyMgr::GetInstance().GetEventPageSwitchStatus("APP_CRASH");
    EXPECT_FALSE(status);
    int result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"pageSwitchLogEnable", "true"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    status = EventPolicyMgr::GetInstance().GetEventPageSwitchStatus("APP_CRASH");
    EXPECT_TRUE(status);
}
/**
 * @tc.name: HiAppEventPolicyTest014
 * @tc.desc: test migration from cache/eventConfig to files/eventConfig
 * @tc.type: FUNC
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest014, TestSize.Level0)
{
    const std::string cacheDir = "/data/test/mig_policy/cache";
    const std::string filesDir = "/data/test/mig_policy/files";
    const std::string oldDir = cacheDir + "/eventConfig";
    const std::string newDir = filesDir + "/eventConfig";

    ASSERT_TRUE(FileUtil::ForceCreateDirectory(oldDir));
    ASSERT_TRUE(FileUtil::SetDirXattr(oldDir, "user.event_config.test_key", "test_value"));

    ApplicationContextMock* contextMock = new ApplicationContextMock();
    ASSERT_NE(contextMock, nullptr);
    EXPECT_CALL(*contextMock, GetCacheDir())
        .WillRepeatedly(::testing::Return(cacheDir));
    EXPECT_CALL(*contextMock, GetFilesDir())
        .WillRepeatedly(::testing::Return(filesDir));
    g_applicationContext.reset(contextMock);

    std::string configDir = EventPolicyUtils::GetInstance().GetConfigDir("/eventConfig");
    EXPECT_EQ(configDir, newDir);

    EXPECT_FALSE(FileUtil::IsFileExists(oldDir));
    EXPECT_TRUE(FileUtil::IsFileExists(newDir));
    std::string value;
    EXPECT_TRUE(FileUtil::GetDirXattr(newDir, "user.event_config.test_key", value));
    EXPECT_EQ(value, "test_value");

    g_applicationContext = nullptr;
    (void)FileUtil::ForceRemoveDirectory("/data/test/mig_policy");
}

/**
 * @tc.name: HiAppEventPolicyTest015
 * @tc.desc: test migration of cache/eventConfig to files/eventConfig on first config call,
 *           not migrate cache/rawheap to files/rawheap.
 * @tc.type: FUNC
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest015, TestSize.Level0)
{
    const std::string cacheDir = "/data/test/mig_policy2/cache";
    const std::string filesDir = "/data/test/mig_policy2/files";
    const std::string oldRawheapDir = cacheDir + "/rawheap";
    const std::string newRawheapDir = filesDir + "/rawheap";
    const std::string oldEventConfigDir = cacheDir + "/eventConfig";
    const std::string newEventConfigDir = filesDir + "/eventConfig";

    ASSERT_TRUE(FileUtil::ForceCreateDirectory(oldRawheapDir));
    ASSERT_TRUE(FileUtil::SetDirXattr(oldRawheapDir, "user.event_config.rawheap_key", "rawheap_value"));
    ASSERT_TRUE(FileUtil::ForceCreateDirectory(oldEventConfigDir));
    ASSERT_TRUE(FileUtil::SetDirXattr(oldEventConfigDir, "user.event_config.ec_key", "ec_value"));

    ApplicationContextMock* contextMock = new ApplicationContextMock();
    ASSERT_NE(contextMock, nullptr);
    EXPECT_CALL(*contextMock, GetCacheDir())
        .WillRepeatedly(::testing::Return(cacheDir));
    EXPECT_CALL(*contextMock, GetFilesDir())
        .WillRepeatedly(::testing::Return(filesDir));
    g_applicationContext.reset(contextMock);

    std::string configDir = EventPolicyUtils::GetInstance().GetConfigDir("/eventConfig");
    EXPECT_EQ(configDir, newEventConfigDir);

    EXPECT_FALSE(FileUtil::IsFileExists(newRawheapDir));
    EXPECT_TRUE(FileUtil::IsFileExists(oldRawheapDir));
    std::string rawheapValue;
    EXPECT_FALSE(FileUtil::GetDirXattr(newRawheapDir, "user.event_config.rawheap_key", rawheapValue));
    EXPECT_NE(rawheapValue, "rawheap_value");

    EXPECT_FALSE(FileUtil::IsFileExists(oldEventConfigDir));
    EXPECT_TRUE(FileUtil::IsFileExists(newEventConfigDir));
    std::string ecValue;
    EXPECT_TRUE(FileUtil::GetDirXattr(newEventConfigDir, "user.event_config.ec_key", ecValue));
    EXPECT_EQ(ecValue, "ec_value");

    g_applicationContext = nullptr;
    (void)FileUtil::ForceRemoveDirectory("/data/test/mig_policy2");
}

/**
 * @tc.name: HiAppEventPolicyTest016
 * @tc.desc: verify pageSwitchLogEnable is persisted to xattr with runningId prefix for each policy.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest016, TestSize.Level0)
{
    SetTestContext();
    const std::string configDir = TEST_DIR + "/eventConfig";
    std::string value;

    int result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"pageSwitchLogEnable", "true"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    EXPECT_TRUE(FileUtil::GetDirXattr(configDir, "user.event_config.pageSwitchLogEnable1", value));
    EXPECT_EQ(value, "123456,true");

    result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"pageSwitchLogEnable", "false"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    EXPECT_TRUE(FileUtil::GetDirXattr(configDir, "user.event_config.pageSwitchLogEnable1", value));
    EXPECT_EQ(value, "123456,false");

    result = EventPolicyMgr::GetInstance().SetEventPolicy("appFreezePolicy", {{"pageSwitchLogEnable", "true"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    EXPECT_TRUE(FileUtil::GetDirXattr(configDir, "user.event_config.pageSwitchLogEnable2", value));
    EXPECT_EQ(value, "123456,true");

    result = EventPolicyMgr::GetInstance().SetEventPolicy("addressSanitizerPolicy", {{"pageSwitchLogEnable", "true"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    EXPECT_TRUE(FileUtil::GetDirXattr(configDir, "user.event_config.pageSwitchLogEnable0", value));
    EXPECT_EQ(value, "123456,true");

    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy", {{"pageSwitchLogEnable", "true"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    EXPECT_TRUE(FileUtil::GetDirXattr(configDir, "user.event_config.pageSwitchLogEnable3", value));
    EXPECT_EQ(value, "123456,true");
}

/**
 * @tc.name: HiAppEventPolicyTest017
 * @tc.desc: verify appCrash publishOnNextLaunch and collectMinidump are persisted to xattr without runningId prefix.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest017, TestSize.Level0)
{
    SetTestContext();
    const std::string configDir = TEST_DIR + "/eventConfig";
    std::string value;

    int result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"publishOnNextLaunch", "true"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    EXPECT_TRUE(FileUtil::GetDirXattr(configDir, "user.event_config.publishOnNextLaunch", value));
    EXPECT_EQ(value, "true");

    result = EventPolicyMgr::GetInstance().SetEventPolicy("APP_CRASH", {{"publish_on_next_launch", "false"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    EXPECT_TRUE(FileUtil::GetDirXattr(configDir, "user.event_config.publishOnNextLaunch", value));
    EXPECT_EQ(value, "false");

    result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"collectMinidump", "true"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    EXPECT_TRUE(FileUtil::GetDirXattr(configDir, "user.event_config.minidump", value));
    EXPECT_EQ(value, "true");

    result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"collect_minidump", "false"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    EXPECT_TRUE(FileUtil::GetDirXattr(configDir, "user.event_config.minidump", value));
    EXPECT_EQ(value, "false");
}

/**
 * @tc.name: HiAppEventPolicyTest018
 * @tc.desc: verify cpuUsageHigh config is persisted to xattr with original values.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest018, TestSize.Level0)
{
    SetTestContext();
    const std::string configDir = TEST_DIR + "/eventConfig";
    std::string value;

    std::map<std::string, std::string> cfg = {{"foregroundLoadThreshold", "11"}, {"backgroundLoadThreshold", "22"},
        {"threadLoadThreshold", "33"}, {"perfLogCaptureCount", "44"}, {"threadLoadInterval", "55"}};
    int result = EventPolicyMgr::GetInstance().SetEventPolicy("cpuUsageHighPolicy", cfg);
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);

    EXPECT_TRUE(FileUtil::GetDirXattr(configDir, "user.event_config.foregroundLoadThreshold", value));
    EXPECT_EQ(value, "11");
    EXPECT_TRUE(FileUtil::GetDirXattr(configDir, "user.event_config.backgroundLoadThreshold", value));
    EXPECT_EQ(value, "22");
    EXPECT_TRUE(FileUtil::GetDirXattr(configDir, "user.event_config.threadLoadThreshold", value));
    EXPECT_EQ(value, "33");
    EXPECT_TRUE(FileUtil::GetDirXattr(configDir, "user.event_config.perfLogCaptureCount", value));
    EXPECT_EQ(value, "44");
    EXPECT_TRUE(FileUtil::GetDirXattr(configDir, "user.event_config.threadLoadInterval", value));
    EXPECT_EQ(value, "55");
}

/**
 * @tc.name: HiAppEventPolicyTest019
 * @tc.desc: verify resourceOverlimit config persisted to rawheap/eventConfig xattr with correct value format.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest019, TestSize.Level0)
{
    SetTestContext();
    const std::string rawheapDir = TEST_DIR + "/rawheap";
    const std::string configDir = TEST_DIR + "/eventConfig";
    std::string value;

    int result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy",
        {{"jsHeapLogtype", "event_rawheap"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    EXPECT_TRUE(FileUtil::GetDirXattr(rawheapDir, "user.event_config.js_heap_logtype", value));
    EXPECT_EQ(value, "123456,event_rawheap");

    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy",
        {{"v8HeapLogEnable", "true"}, {"jsvmHeapLogEnable", "false"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    EXPECT_TRUE(FileUtil::GetDirXattr(rawheapDir, "user.event_config.v8_heap_log_enable", value));
    EXPECT_EQ(value, "123456,1");
    EXPECT_TRUE(FileUtil::GetDirXattr(rawheapDir, "user.event_config.jsvm_heap_log_enable", value));
    EXPECT_EQ(value, "123456,0");

    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy",
        {{"useRefinedLogFileName", "true"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    EXPECT_TRUE(FileUtil::GetDirXattr(configDir, "user.event_config.useRefinedLogFileName", value));
    EXPECT_EQ(value, "true");
}

/**
 * @tc.name: HiAppEventPolicyTest020
 * @tc.desc: verify page-tab event names that are not registered keys fail and leave no xattr side effect.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest020, TestSize.Level0)
{
    SetTestContext();
    const std::string configDir = TEST_DIR + "/eventConfig";
    std::string value;

    int result = EventPolicyMgr::GetInstance().SetEventPolicy("ADDRESS_SANITIZER", {{"pageSwitchLogEnable", "true"}});
    EXPECT_EQ(result, ErrorCode::ERROR_INVALID_PARAM_VALUE);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("APP_FREEZE", {{"pageSwitchLogEnable", "true"}});
    EXPECT_EQ(result, ErrorCode::ERROR_INVALID_PARAM_VALUE);
    EXPECT_FALSE(FileUtil::GetDirXattr(configDir, "user.event_config.pageSwitchLogEnable0", value));
    EXPECT_FALSE(FileUtil::GetDirXattr(configDir, "user.event_config.pageSwitchLogEnable2", value));

    result = EventPolicyMgr::GetInstance().SetEventPolicy("APP_CRASH", {{"pageSwitchLogEnable", "true"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    EXPECT_TRUE(FileUtil::GetDirXattr(configDir, "user.event_config.pageSwitchLogEnable1", value));
    EXPECT_EQ(value, "123456,true");

    result = EventPolicyMgr::GetInstance().SetEventPolicy("RESOURCE_OVERLIMIT", {{"pageSwitchLogEnable", "true"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    EXPECT_TRUE(FileUtil::GetDirXattr(configDir, "user.event_config.pageSwitchLogEnable3", value));
    EXPECT_EQ(value, "123456,true");
}

/**
 * @tc.name: HiAppEventPolicyTest021
 * @tc.desc: verify config dir is created only when context is available.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest021, TestSize.Level0)
{
    g_applicationContext = nullptr;
    int result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"pageSwitchLogEnable", "true"}});
    EXPECT_EQ(result, ErrorCode::ERROR_UNKNOWN);
    EXPECT_FALSE(FileUtil::IsFileExists(TEST_DIR + "/eventConfig"));

    SetTestContext();
    result = EventPolicyMgr::GetInstance().SetEventPolicy("appCrashPolicy", {{"pageSwitchLogEnable", "true"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    EXPECT_TRUE(FileUtil::IsFileExists(TEST_DIR + "/eventConfig"));

    result = EventPolicyMgr::GetInstance().SetEventPolicy("resourceOverlimitPolicy",
        {{"jsHeapLogtype", "event_rawheap"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    EXPECT_TRUE(FileUtil::IsFileExists(TEST_DIR + "/rawheap"));
}
 
/**
 * @tc.name: HiAppEventPolicyTest012_1
 * @tc.desc: test the SetEventPolicy func for scrollJankPolicy with valid scrollJankThreshold.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest022, TestSize.Level0)
{
    int result = EventPolicyMgr::GetInstance().SetEventPolicy("scrollJankPolicy", {{"scrollJankThreshold", "50"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    EXPECT_EQ(PerfMonitorAdapter::GetInstance().GetScrollJankThreshold(), 50);
 
    result = EventPolicyMgr::GetInstance().SetEventPolicy("scrollJankPolicy", {{"scroll_jank_threshold", "33"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    EXPECT_EQ(PerfMonitorAdapter::GetInstance().GetScrollJankThreshold(), 33);
 
    result = EventPolicyMgr::GetInstance().SetEventPolicy("scrollJankPolicy", {{"scrollJankThreshold", "100"}});
    EXPECT_EQ(result, ErrorCode::HIAPPEVENT_VERIFY_SUCCESSFUL);
    EXPECT_EQ(PerfMonitorAdapter::GetInstance().GetScrollJankThreshold(), 100);
}
 
/**
 * @tc.name: HiAppEventPolicyTest012_2
 * @tc.desc: test the SetEventPolicy func for scrollJankPolicy with invalid scrollJankThreshold.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest023, TestSize.Level0)
{
    EventPolicyMgr::GetInstance().SetEventPolicy("scrollJankPolicy", {{"scrollJankThreshold", "100"}});
    int result = EventPolicyMgr::GetInstance().SetEventPolicy("scrollJankPolicy", {{"scrollJankThreshold", "32"}});
    EXPECT_EQ(result, ErrorCode::ERROR_INVALID_PARAM_VALUE);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("scrollJankPolicy", {{"scrollJankThreshold", "0"}});
    EXPECT_EQ(result, ErrorCode::ERROR_INVALID_PARAM_VALUE);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("scrollJankPolicy", {{"scrollJankThreshold", "-1"}});
    EXPECT_EQ(result, ErrorCode::ERROR_INVALID_PARAM_VALUE);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("scrollJankPolicy", {{"scrollJankThreshold", "abc"}});
    EXPECT_EQ(result, ErrorCode::ERROR_INVALID_PARAM_VALUE);
    result = EventPolicyMgr::GetInstance().SetEventPolicy("scrollJankPolicy", {{"invalidKey", "50"}});
    EXPECT_EQ(result, ErrorCode::ERROR_INVALID_PARAM_VALUE);
    EXPECT_EQ(PerfMonitorAdapter::GetInstance().GetScrollJankThreshold(), 100);
}
 
/**
 * @tc.name: HiAppEventPolicyTest012_3
 * @tc.desc: test the SetEventPolicy func for scrollJankPolicy with uint8_t config.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest024, TestSize.Level0)
{
    std::map<uint8_t, uint32_t> configMap = {{0, 0}};
    int result = EventPolicyMgr::GetInstance().SetEventPolicy("scrollJankPolicy", configMap);
    EXPECT_EQ(result, -1);
}
 
/**
 * @tc.name: HiAppEventPolicyTest012_4
 * @tc.desc: test PerfMonitorAdapter stores the scroll jank threshold without range checking.
 * @tc.type: FUNC
 * @tc.require: issueI5NTOS
 */
HWTEST_F(HiAppEventPolicyTest, HiAppEventPolicyTest025, TestSize.Level0)
{
    PerfMonitorAdapter::GetInstance().SetScrollJankThreshold(DEFAULT_SCROLL_JANK_THRESHOLD);
    EXPECT_EQ(PerfMonitorAdapter::GetInstance().GetScrollJankThreshold(), DEFAULT_SCROLL_JANK_THRESHOLD);

    PerfMonitorAdapter::GetInstance().SetScrollJankThreshold(33);
    EXPECT_EQ(PerfMonitorAdapter::GetInstance().GetScrollJankThreshold(), 33);
    PerfMonitorAdapter::GetInstance().SetScrollJankThreshold(33 - 1);
    EXPECT_EQ(PerfMonitorAdapter::GetInstance().GetScrollJankThreshold(), 33 - 1);

    PerfMonitorAdapter::GetInstance().SetScrollJankThreshold(0);
    EXPECT_EQ(PerfMonitorAdapter::GetInstance().GetScrollJankThreshold(), 0);
}
}  // OHOS