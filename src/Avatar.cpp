// Shows your Beat Saber multiplayer avatar in solo songs.
// Method follows the Quest Replay mod by Metalit.
#include "BeatSaber/BeatAvatarSDK/AvatarDataModel.hpp"
#include "BeatSaber/BeatAvatarSDK/BeatAvatarPoseController.hpp"
#include "BeatSaber/BeatAvatarSDK/BeatAvatarVisualController.hpp"
#include "GlobalNamespace/BeatAvatarEditorFlowCoordinator.hpp"
#include "GlobalNamespace/PlayerTransforms.hpp"
#include "UnityEngine/GameObject.hpp"
#include "UnityEngine/Quaternion.hpp"
#include "UnityEngine/Resources.hpp"
#include "UnityEngine/Transform.hpp"
#include "beatsaber-hook/shared/utils/hooking.hpp"
#include "logging.hpp"

using namespace BeatSaber::BeatAvatarSDK;

static SafePtrUnity<BeatAvatarPoseController> avatar;
static void* triedFor = nullptr;

static void CreateAvatar(UnityEngine::Transform* parent) {
    for (auto menu : UnityEngine::Resources::FindObjectsOfTypeAll<GlobalNamespace::BeatAvatarEditorFlowCoordinator*>()) {
        if (!menu || !menu->_avatarDataModel || !menu->_avatarContainerGameObject) continue;
        auto container = menu->_avatarContainerGameObject->get_transform();
        if (container->get_childCount() == 0) continue;
        auto source = container->GetChild(0)->GetComponent<BeatAvatarPoseController*>();
        if (!source) continue;

        auto copy = UnityEngine::Object::Instantiate(source);
        auto visual = copy->GetComponent<BeatAvatarVisualController*>();
        visual->_avatarPartsModel = menu->_avatarDataModel->_avatarPartsModel;
        visual->UpdateAvatarVisual(menu->_avatarDataModel->avatarData);

        auto transform = copy->get_transform();
        transform->SetParent(parent, false);
        transform->set_localPosition({0, 0, 0});
        transform->set_localScale({1, 1, 1});
        copy->get_gameObject()->SetActive(true);
        // Layer 3 is "third person only", so it stays out of your headset view.
        for (auto part : copy->GetComponentsInChildren<UnityEngine::Transform*>(true)) part->get_gameObject()->set_layer(3);
        avatar = copy.ptr();
        INFO("Created the multiplayer avatar");
        return;
    }
    WARNING("Avatar not found. Open the avatar editor once, then play a song");
}

MAKE_HOOK_MATCH(AvatarFollow, &GlobalNamespace::PlayerTransforms::Update, void, GlobalNamespace::PlayerTransforms* self) {
    AvatarFollow(self);

    auto head = self->_headTransform;
    auto left = self->_leftHandTransform;
    auto right = self->_rightHandTransform;
    if (!head || !left || !right) return;
    auto parent = head->get_parent();
    if (!parent) return;

    if (!avatar) {
        if (triedFor == self) return;
        triedFor = self;
        CreateAvatar(parent.ptr());
        if (!avatar) return;
    }

    auto toLocal = UnityEngine::Quaternion::Inverse(parent->get_rotation());
    auto position = [&](auto& t) { return parent->InverseTransformPoint(t->get_position()); };
    auto rotation = [&](auto& t) { return UnityEngine::Quaternion::op_Multiply(toLocal, t->get_rotation()); };
    avatar->UpdateTransforms(position(head), position(left), position(right), rotation(head), rotation(left), rotation(right));
}

void InstallBsAvatar() {
    static auto avatarLogger = Paper::ConstLoggerContext("BeatCam");
    INSTALL_HOOK(avatarLogger, AvatarFollow);
}
