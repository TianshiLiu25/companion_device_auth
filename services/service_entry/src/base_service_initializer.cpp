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

#include "base_service_initializer.h"

#include <memory>
#include <new>
#include <vector>

#include "iam_check.h"
#include "iam_logger.h"

#include "access_token_kit_adapter_impl.h"
#include "adapter_manager.h"
#include "common_defines.h"
#include "companion_manager_impl.h"
#include "cross_device_comm_manager_impl.h"
#include "driver_manager_adapter_impl.h"
#include "event_manager_adapter_impl.h"
#include "fwk_comm_manager.h"
#include "host_binding_manager_impl.h"
#include "icross_device_channel.h"
#include "idm_adapter_impl.h"
#include "incoming_message_handler_registry.h"
#include "misc_manager_impl.h"
#include "request_factory_impl.h"
#include "request_manager_impl.h"
#include "sa_manager_adapter_impl.h"
#include "security_agent_imp.h"
#include "security_command_adapter_impl.h"
#include "singleton_manager.h"
#include "soft_bus_channel.h"
#include "subscription_manager.h"
#include "system_param_manager_impl.h"
#include "time_keeper_impl.h"
#include "user_auth_adapter_impl.h"
#include "user_id_manager.h"

#undef LOG_TAG
#define LOG_TAG "CDA_BaseServiceInitializer"

namespace OHOS {
namespace UserIam {
namespace CompanionDeviceAuth {

namespace {
const std::vector<BusinessId> SUPPORTED_BUSINESS_IDS = { BusinessId::DEFAULT };
const std::vector<Capability> LOCAL_CAPABILITIES = { Capability::DELEGATE_AUTH, Capability::TOKEN_AUTH,
    Capability::OBTAIN_TOKEN };
} // namespace

std::shared_ptr<BaseServiceInitializer> BaseServiceInitializer::Create()
{
    IAM_LOGI("Start");

    if (!CreateStep1()) {
        IAM_LOGE("failed to execute CreateStep1");
        return nullptr;
    }

    auto registry = CreateStep2();
    if (registry == nullptr) {
        IAM_LOGE("failed to execute CreateStep2");
        return nullptr;
    }

    return CreateStep3(registry);
}

bool BaseServiceInitializer::CreateStep1()
{
    auto &adapterManager = AdapterManager::GetInstance();

    auto timeKeeper = TimeKeeperImpl::Create();
    ENSURE_OR_RETURN_VAL(timeKeeper != nullptr, false);
    adapterManager.SetTimeKeeper(timeKeeper);

    auto accessTokenKitAdapter = std::make_shared<AccessTokenKitAdapterImpl>();
    adapterManager.SetAccessTokenKitAdapter(accessTokenKitAdapter);

    auto eventManagerAdapter = std::make_shared<EventManagerAdapterImpl>();
    adapterManager.SetEventManagerAdapter(eventManagerAdapter);

    auto saManagerAdapter = std::make_shared<SaManagerAdapterImpl>();
    adapterManager.SetSaManagerAdapter(saManagerAdapter);

    auto securityCommandAdapter = SecurityCommandAdapterImpl::Create();
    ENSURE_OR_RETURN_VAL(securityCommandAdapter != nullptr, false);
    adapterManager.SetSecurityCommandAdapter(securityCommandAdapter);

    auto systemParamManager = SystemParamManagerImpl::Create();
    ENSURE_OR_RETURN_VAL(systemParamManager != nullptr, false);
    adapterManager.SetSystemParamManager(systemParamManager);

    auto userIdManager = IUserIdManager::Create();
    ENSURE_OR_RETURN_VAL(userIdManager != nullptr, false);
    adapterManager.SetUserIdManager(userIdManager);

#ifdef HAS_USER_AUTH_FRAMEWORK
    auto userAuthAdapter = std::make_shared<UserAuthAdapterImpl>();
    adapterManager.SetUserAuthAdapter(userAuthAdapter);

    auto driverManagerAdapter = std::make_shared<DriverManagerAdapterImpl>();
    adapterManager.SetDriverManagerAdapter(driverManagerAdapter);

    auto idmAdapter = IdmAdapterImpl::Create();
    ENSURE_OR_RETURN_VAL(idmAdapter != nullptr, false);
    adapterManager.SetIdmAdapter(idmAdapter);
#endif

    return true;
}

std::shared_ptr<IncomingMessageHandlerRegistry> BaseServiceInitializer::CreateStep2()
{
    auto &singletonManager = SingletonManager::GetInstance();

    auto requestManager = RequestManagerImpl::Create();
    ENSURE_OR_RETURN_VAL(requestManager != nullptr, nullptr);
    singletonManager.SetRequestManager(requestManager);

    auto requestFactory = RequestFactoryImpl::Create();
    ENSURE_OR_RETURN_VAL(requestFactory != nullptr, nullptr);
    singletonManager.SetRequestFactory(requestFactory);

    auto miscManager = MiscManagerImpl::Create();
    ENSURE_OR_RETURN_VAL(miscManager != nullptr, nullptr);
    singletonManager.SetMiscManager(miscManager);

#ifndef ENABLE_TEST
    auto securityAgent = SecurityAgentImpl::Create();
    ENSURE_OR_RETURN_VAL(securityAgent != nullptr, nullptr);
    singletonManager.SetSecurityAgent(securityAgent);
#endif // ENABLE_TEST

    auto registry = IncomingMessageHandlerRegistry::Create();
    ENSURE_OR_RETURN_VAL(registry != nullptr, nullptr);
    singletonManager.SetIncomingMessageHandlerRegistry(registry);

    return registry;
}

std::shared_ptr<BaseServiceInitializer> BaseServiceInitializer::CreateStep3(
    const std::shared_ptr<IncomingMessageHandlerRegistry> &registry)
{
    auto &singletonManager = SingletonManager::GetInstance();

    std::vector<std::shared_ptr<ICrossDeviceChannel>> channels;

#ifdef HAS_SOFT_BUS_CHANNEL
    auto softBusChannel = SoftBusChannel::Create();
    if (softBusChannel != nullptr) {
        channels.push_back(softBusChannel);
    }
#endif

    auto crossDeviceCommManager =
        CrossDeviceCommManagerImpl::Create(SUPPORTED_BUSINESS_IDS, LOCAL_CAPABILITIES, channels);
    ENSURE_OR_RETURN_VAL(crossDeviceCommManager != nullptr, nullptr);
    singletonManager.SetCrossDeviceCommManager(crossDeviceCommManager);

    auto companionManager = CompanionManagerImpl::Create();
    ENSURE_OR_RETURN_VAL(companionManager != nullptr, nullptr);
    singletonManager.SetCompanionManager(companionManager);

    auto hostBindingManager = HostBindingManagerImpl::Create();
    ENSURE_OR_RETURN_VAL(hostBindingManager != nullptr, nullptr);
    singletonManager.SetHostBindingManager(hostBindingManager);

    bool registerSuccess = registry->RegisterHandlers();
    ENSURE_OR_RETURN_VAL(registerSuccess, nullptr);

    bool startSuccess = crossDeviceCommManager->Start();
    ENSURE_OR_RETURN_VAL(startSuccess, nullptr);

    auto subscriptionManager = std::make_shared<SubscriptionManager>();

#ifdef HAS_USER_AUTH_FRAMEWORK
    if (FwkCommManager::Create() == nullptr) {
        IAM_LOGE("failed to create FwkCommManager");
        return nullptr;
    }
#endif

    auto initializer = std::shared_ptr<BaseServiceInitializer>(new (std::nothrow) BaseServiceInitializer(subscriptionManager));
    ENSURE_OR_RETURN_VAL(initializer != nullptr, nullptr);
    IAM_LOGI("End");
    return initializer;
}

BaseServiceInitializer::BaseServiceInitializer(std::shared_ptr<SubscriptionManager> subscriptionManager)
    : subscriptionManagerHolder_(std::move(subscriptionManager))
{
}

std::shared_ptr<SubscriptionManager> BaseServiceInitializer::GetSubscriptionManager() const
{
    return subscriptionManagerHolder_;
}

} // namespace CompanionDeviceAuth
} // namespace UserIam
} // namespace OHOS
