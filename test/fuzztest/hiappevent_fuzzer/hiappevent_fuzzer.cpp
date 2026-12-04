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

#include "appevent_store_init.h"
#include <cstdint>
#include <cstddef>
#include "app_event_observer_mgr.h"
#include "app_event_store.h"
#include "fuzz_cases.h"
#include "hiappevent_api_metric.h"

namespace {
constexpr size_t MIN_FUZZ_DATA_SIZE = 2;
constexpr uint64_t FUZZ_CLEAR_INTERVAL = 10000;
uint64_t g_clearIterCnt = 0;
}


extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    OHOS::HiviewDFX::AppEventStoreInit::GetInstance(); // init db
    if (data == nullptr || size < MIN_FUZZ_DATA_SIZE) {
        return 0;
    }
    if (++g_clearIterCnt % FUZZ_CLEAR_INTERVAL == 0) {
        OHOS::HiviewDFX::HiAppEvent::ApiMetricProcessor::GetInstance().ClearApiStats();
        OHOS::HiviewDFX::AppEventObserverMgr::GetInstance().ClearModules();
        OHOS::HiviewDFX::AppEventStore::GetInstance().DeleteCustomEventParams();
    }
    FuzzHiappeventBase(data, size);
    FuzzHiappeventC(data, size);
    FuzzHiappeventConfig(data, size);
    FuzzHiappeventWrite(data, size);
    FuzzHiappeventClean(data, size);
    FuzzHiappeventUserinfo(data, size);
    FuzzHiappeventFacade(data, size);
    FuzzHiappeventVerify(data, size);
    FuzzAppEventUtil(data, size);
    return 0;
}
