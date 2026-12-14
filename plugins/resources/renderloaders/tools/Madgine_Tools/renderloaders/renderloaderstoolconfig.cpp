#include "../renderloaderstoolslib.h"

#include "renderloaderstoolconfig.h"

#include "Modules/uniquecomponent/uniquecomponentcollector.h"

#include "Madgine/renderloaders/shaderobject.h"
#include "Madgine/resources/resourceloaderbase.h"
#include "Madgine/resources/resourcemanager.h"

#include "Meta/reflect/metatable_impl.h"
#include "Meta/serialize/serializetable_impl.h"

#include "Madgine_Tools/inspector/inspector.h"
#include "Madgine_Tools/renderer/imroot.h"
#include "imgui/imgui.h"
#include "imgui/imguiaddons.h"

UNIQUECOMPONENT(Engine::Tools::RenderLoadersToolConfig);

METATABLE_BEGIN_BASE(Engine::Tools::RenderLoadersToolConfig, Engine::Tools::ToolBase)
METATABLE_END(Engine::Tools::RenderLoadersToolConfig)

SERIALIZETABLE_INHERIT_BEGIN(Engine::Tools::RenderLoadersToolConfig, Engine::Tools::ToolBase)
SERIALIZETABLE_END(Engine::Tools::RenderLoadersToolConfig)

namespace Engine {
namespace Tools {

    RenderLoadersToolConfig::RenderLoadersToolConfig(ImRoot &root)
        : Tool<RenderLoadersToolConfig>(root)
    {
    }

    Threading::Task<bool> RenderLoadersToolConfig::init()
    {
        Resources::ResourceManager &mgr = Resources::ResourceManager::getSingleton();

        Inspector &inspector = mRoot.getTool<Inspector>();

        inspector.addTypeHandler<Render::ShaderObjectBase>([](const Traced<Render::ShaderObjectBase *> &s, bool editable) {
            std::string current = "<NULL>";
            if (s.get()) {
                current = s.get()->name();
            }
            bool changed = false;
            if (ImGui::BeginCombo("##ShaderSelect", current.c_str())) {
                if (ImGui::MenuItem("<NULL>") && s.get()) {
                    s.get() = nullptr;
                    changed = true;
                }
                for (const auto& [name, object] : Render::shaderCache().mShaders) {
                    if (ImGui::MenuItem(name.c_str()) && s.get() != object) {
                        s.get() = object;
                        changed = true;
                    }
                }
                ImGui::EndCombo();
            }
            return changed;
        });

        co_return co_await ToolBase::init();
    }

    void RenderLoadersToolConfig::renderMenu()
    {
    }

    std::string_view RenderLoadersToolConfig::key() const
    {
        return "RenderLoadersToolConfig";
    }

}
}
