#pragma once

#include "Madgine_Tools/toolbase.h"
#include "Madgine_Tools/toolscollector.h"

namespace Engine {
namespace Tools {

    struct RenderLoadersToolConfig : public Tool<RenderLoadersToolConfig> {

        SERIALIZABLEUNIT(RenderLoadersToolConfig)

        RenderLoadersToolConfig(ImRoot &root);

        Threading::Task<bool> init() override;

        std::string_view key() const override;

        void renderMenu() override;

    private:
    };

}
}