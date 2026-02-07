/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#ifndef BASE_SERVICE_INITIALIZER_H
#define BASE_SERVICE_INITIALIZER_H

#include <memory>

#include "nocopyable.h"

namespace OHOS {
namespace UserIam {
namespace CompanionDeviceAuth {

class SubscriptionManager;

class BaseServiceInitializer : public NoCopyable {
public:
    static std::shared_ptr<BaseServiceInitializer> Create();

    std::shared_ptr<SubscriptionManager> GetSubscriptionManager() const;

private:
    static bool CreateStep1();
    static std::shared_ptr<class IncomingMessageHandlerRegistry> CreateStep2();
    static std::shared_ptr<BaseServiceInitializer> CreateStep3(
        const std::shared_ptr<class IncomingMessageHandlerRegistry> &registry);

    explicit BaseServiceInitializer(std::shared_ptr<SubscriptionManager> subscriptionManager);
    std::shared_ptr<SubscriptionManager> subscriptionManagerHolder_;
};

} // namespace CompanionDeviceAuth
} // namespace UserIam
} // namespace OHOS

#endif // BASE_SERVICE_INITIALIZER_H
