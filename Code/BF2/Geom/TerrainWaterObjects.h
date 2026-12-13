// The water cells' object parameters. [FIX] As shipped there were 256 and no bound: a wide or far view
// shows more cells, and the next one took memory past the end. A block that runs out now leads to
// another one; a queued cell keeps its address, so none is moved or freed before the terrain goes.
#ifndef GEOM_TERRAINWATEROBJECTS_H
#define GEOM_TERRAINWATEROBJECTS_H

#include "../../RendDX9Abi/BfMemory.h"
#include "../RendDX9/Ra/RaShader.h"

namespace dice {
namespace hfe {
namespace geom {

const int waterObjectBytes = 548;
const int waterObjectsPerBlock = 256;

// A block: a count word, the objects, the next block's objects. The address kept is the first object's.
inline unsigned char*& nextWaterObjects(unsigned char* objects)
{
    return *reinterpret_cast<unsigned char**>(objects + waterObjectBytes * waterObjectsPerBlock);
}

inline unsigned char* createWaterObjects()
{
    unsigned char* const block = static_cast<unsigned char*>(
        ::renddx9abi::engineAlloc(4u + waterObjectBytes * waterObjectsPerBlock + sizeof(unsigned char*)));
    if (!block)
        return 0;
    *reinterpret_cast<int*>(block) = waterObjectsPerBlock;
    unsigned char* const objects = block + 4;
    for (int i = 0; i < waterObjectsPerBlock; ++i)
        dx9rend::Ra::raObjectParametersConstruct(objects + waterObjectBytes * i);
    nextWaterObjects(objects) = 0;
    return objects;
}

inline void destroyWaterObjects(unsigned char* objects)
{
    while (objects)
    {
        unsigned char* const next = nextWaterObjects(objects);
        for (int i = waterObjectsPerBlock - 1; i >= 0; --i)
            dx9rend::Ra::raObjectParametersDestroy(objects + waterObjectBytes * i);
        ::renddx9abi::engineFree(objects - 4);
        objects = next;
    }
}

// The index-th object, with a new block where the last one ends; null when there is no memory.
inline unsigned char* waterObject(unsigned char* objects, int index)
{
    for (; objects && index >= waterObjectsPerBlock; index -= waterObjectsPerBlock)
    {
        unsigned char*& next = nextWaterObjects(objects);
        if (!next)
            next = createWaterObjects();
        objects = next;
    }
    return objects ? objects + waterObjectBytes * index : 0;
}

} // namespace geom
} // namespace hfe
} // namespace dice

#endif
