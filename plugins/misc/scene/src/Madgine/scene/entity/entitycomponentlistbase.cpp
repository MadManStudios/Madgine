#include "../../scenelib.h"

#include "entitycomponentlistbase.h"

#include "Meta/serialize/operations.h"

namespace Engine {
namespace Scene {
    namespace Entity {

        Serialize::StreamResult EntityComponentListBase::applyMap(EntityComponentBase &comp, Serialize::FormattedSerializeStream &in, bool success)
        {
            return getSerialized(comp).applyMap(in, success);
        }

    }
}
}