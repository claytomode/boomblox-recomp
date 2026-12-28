// Feasibility spike: two EASTL 1.x template constructors as instantiated by
// Boom Blox (0x8003B63C vector base, 0x8004C290 list base). Written from the
// shape of open-source EASTL 1.x (paulhodge/EASTL 1.11; the game has an earlier
// 1.0x). The game's allocator class is ours: its constructor (0x80009F24) is
// empty and not inlined.

namespace PQRS {
class Allocator {
public:
    Allocator(const char* name);
};
}  // namespace PQRS

namespace eastl {

template <typename T, typename Allocator>
struct VectorBase {
    T* mpBegin;
    T* mpEnd;
    T* mpCapacity;
    Allocator mAllocator;
    VectorBase();
};

template <typename T, typename Allocator>
inline VectorBase<T, Allocator>::VectorBase()
    : mpBegin(0), mpEnd(0), mpCapacity(0), mAllocator("EASTL vector") {}

struct ListNodeBase {
    ListNodeBase* mpNext;
    ListNodeBase* mpPrev;
};

template <typename T, typename Allocator>
struct ListBase {
    ListNodeBase mNode;
    Allocator mAllocator;
    ListBase();
    void DoInit();
};

template <typename T, typename Allocator>
inline ListBase<T, Allocator>::ListBase() : mNode(), mAllocator("EASTL list") {
    DoInit();
}

template <typename T, typename Allocator>
inline void ListBase<T, Allocator>::DoInit() {
    mNode.mpNext = &mNode;
    mNode.mpPrev = &mNode;
}

}  // namespace eastl

void UseVector() { eastl::VectorBase<int, PQRS::Allocator> v; }
void UseList() { eastl::ListBase<int, PQRS::Allocator> l; }
