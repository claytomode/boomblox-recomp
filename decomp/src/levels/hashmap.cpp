// The GroupLoader's two hash maps (EASTL hash_map<Key, Listener*> instantiations) and
// GroupLoader::Load, which walks a group's children and hands each to a listener.
#include "levels.h"

// 0x80033920
bool Key::operator==(const Key& o) const { return strcmp(m_value.AsCString(), o.m_value.AsCString()) == 0; }

namespace PQRS {
namespace Core {
namespace IO {

// ---- iterators over the property map ----

// 0x80034AF4
PropIterBase::PropIterBase(PropNode* n, PropNode** b) : mpNode(n), mpBucket(b) {}

// 0x80034A2C
void PropIterBase::increment() {
    mpNode = mpNode->next;
    while (mpNode == 0) {
        mpNode = *++mpBucket;
    }
}

// 0x80034B44
void PropIterBase::increment_bucket() {
    ++mpBucket;
    while (*mpBucket == 0) {
        ++mpBucket;
    }
    mpNode = *mpBucket;
}

// 0x80034ABC
PropIter::PropIter(PropNode** b) : PropIterBase(*b, b) {}

// 0x80035490
PropIter::PropIter(PropNode* n, PropNode** b) : PropIterBase(n, b) {}

// 0x80035454
PropIter::PropIter(const PropIter& o) : PropIterBase(o.mpNode, o.mpBucket) {}

// 0x80034AA0
PropEntry& PropIter::operator*() const { return mpNode->value; }

// 0x800349FC
PropIter& PropIter::operator++() {
    increment();
    return *this;
}

// 0x8003535C
PropConstIter::PropConstIter(const PropIter& o) : PropIterBase(o.mpNode, o.mpBucket) {}

// 0x80035354
const PropEntry& PropConstIter::operator*() const { return mpNode->value; }

// 0x800349E0
bool operator!=(const PropIterBase& a, const PropIterBase& b) { return a.mpNode != b.mpNode; }

// ---- iterators over the group map ----

// 0x800348C8
GroupIterBase::GroupIterBase(GroupNode* n, GroupNode** b) : mpNode(n), mpBucket(b) {}

// 0x80034800
void GroupIterBase::increment() {
    mpNode = mpNode->next;
    while (mpNode == 0) {
        mpNode = *++mpBucket;
    }
}

// 0x80034918
void GroupIterBase::increment_bucket() {
    ++mpBucket;
    while (*mpBucket == 0) {
        ++mpBucket;
    }
    mpNode = *mpBucket;
}

// 0x80034890
GroupIter::GroupIter(GroupNode** b) : GroupIterBase(*b, b) {}

// 0x80035860
GroupIter::GroupIter(GroupNode* n, GroupNode** b) : GroupIterBase(n, b) {}

// 0x80035824
GroupIter::GroupIter(const GroupIter& o) : GroupIterBase(o.mpNode, o.mpBucket) {}

// 0x80034874
GroupEntry& GroupIter::operator*() const { return mpNode->value; }

// 0x800347D0
GroupIter& GroupIter::operator++() {
    increment();
    return *this;
}

// 0x800347B4
bool operator!=(const GroupIterBase& a, const GroupIterBase& b) { return a.mpNode != b.mpNode; }

// ---- functors ----

// 0x8003564C
u32 CStrHash::operator()(const char* p) const {
    const u8* s = (const u8*)p;
    u32 c, result = 2166136261U;
    while ((c = *s++) != 0) {
        result = (result * 16777619) ^ c;
    }
    return result;
}

// 0x80035614
u32 KeyHash::operator()(Key k) const { return CStrHash()(k.m_value.AsCString()); }

// 0x80035590
bool KeyEqual::operator()(const Key& a, const Key& b) const { return a == b; }

// 0x800355B4
u32 ModRangeHash::operator()(u32 h, u32 n) const { return h % n; }

// 0x8003559C
const Key& PropUseFirst::operator()(const PropEntry& e) const { return e.first; }

// 0x80035960
const Key& GroupUseFirst::operator()(const GroupEntry& e) const { return e.first; }

// ---- the property map ----

// 0x80035B20
bool PropMap::empty() const { return m_size == 0; }

// 0x80034B00
PropIter PropMap::begin() {
    PropIter i(m_buckets);
    if (!i.mpNode) {
        i.increment_bucket();
    }
    return i;
}

// 0x80034AA8
PropIter PropMap::end() { return PropIter(m_buckets + m_bucketCount); }

// 0x800355C4
u32 PropMap::get_hash_code(const Key& k) const { return m_hash(k); }

// 0x800355A4
u32 PropMap::bucket_index(const Key& k, u32 h, u32 n) const { return m_range(h, n); }

// 0x80035544
bool PropMap::compare(const Key& k, u32 h, PropNode* n) const { return m_equal(k, m_extract(n->value)); }

// 0x800354C0
PropNode* PropMap::DoFindNode(PropNode* n, const Key& k, u32 h) const {
    for (; n; n = n->next) {
        if (compare(k, h, n)) {
            return n;
        }
    }
    return 0;
}

// 0x80035398
PropIter PropMap::find(const Key& k) {
    u32 h = get_hash_code(k);
    u32 i = bucket_index(k, h, m_bucketCount);
    PropNode* n = DoFindNode(m_buckets[i], k, h);
    return n ? PropIter(n, m_buckets + i) : PropIter(m_buckets + m_bucketCount);
}

// 0x8003457C
void PropMap::clear() {
    DoFreeNodes(m_buckets, m_bucketCount);
    m_size = 0;
}

// 0x80034560
void PropMap::DoFreeBuckets(PropNode** b, u32 n) {
    if (n > 1) {
        m_alloc.deallocate(b, (n + 1) * sizeof(PropNode*));
    }
}

// 0x800344FC
PropMap::~PropMap() {
    clear();
    DoFreeBuckets(m_buckets, m_bucketCount);
}

// 0x800344A4
PropHashMap::~PropHashMap() {}

// ---- the group map ----

// 0x80035B10
bool GroupMap::empty() const { return m_size == 0; }

// 0x800348D4
GroupIter GroupMap::begin() {
    GroupIter i(m_buckets);
    if (!i.mpNode) {
        i.increment_bucket();
    }
    return i;
}

// 0x8003487C
GroupIter GroupMap::end() { return GroupIter(m_buckets + m_bucketCount); }

// 0x80035978
u32 GroupMap::get_hash_code(const Key& k) const { return m_hash(k); }

// 0x80035968
u32 GroupMap::bucket_index(const Key& k, u32 h, u32 n) const { return m_range(h, n); }

// 0x80035914
bool GroupMap::compare(const Key& k, u32 h, GroupNode* n) const { return m_equal(k, m_extract(n->value)); }

// 0x80035890
GroupNode* GroupMap::DoFindNode(GroupNode* n, const Key& k, u32 h) const {
    for (; n; n = n->next) {
        if (compare(k, h, n)) {
            return n;
        }
    }
    return 0;
}

// 0x80035768
GroupIter GroupMap::find(const Key& k) {
    u32 h = get_hash_code(k);
    u32 i = bucket_index(k, h, m_bucketCount);
    GroupNode* n = DoFindNode(m_buckets[i], k, h);
    return n ? GroupIter(n, m_buckets + i) : GroupIter(m_buckets + m_bucketCount);
}

// 0x80034468
void GroupMap::clear() {
    DoFreeNodes(m_buckets, m_bucketCount);
    m_size = 0;
}

// 0x8003444C
void GroupMap::DoFreeBuckets(GroupNode** b, u32 n) {
    if (n > 1) {
        m_alloc.deallocate(b, (n + 1) * sizeof(GroupNode*));
    }
}

// 0x800343E8
GroupMap::~GroupMap() {
    clear();
    DoFreeBuckets(m_buckets, m_bucketCount);
}

// 0x80034390
GroupHashMap::~GroupHashMap() {}

// ---- GroupLoader ----

// 0x8003494C
void DeleteListeners(PropIter first, PropIter last) {
    for (; first != last; ++first) {
        delete (*first).second;
        (*first).second = 0;
    }
}

// 0x80034720
void DeleteListeners(GroupIter first, GroupIter last) {
    for (; first != last; ++first) {
        delete (*first).second;
        (*first).second = 0;
    }
}

// 0x80034670
GroupLoader::~GroupLoader() {
    DeleteListeners(m_props.begin(), m_props.end());
    DeleteListeners(m_groups.begin(), m_groups.end());
}

// 0x80035264
bool GroupLoader::HandleProperty(Node* n, bool& ok) {
    if (n->IsProperty()) {
        Property* p = n->AsProperty();
        PropConstIter it = m_props.find(*p->GetName());
        if (it != m_props.end()) {
            if (!(*it).second->OnProperty(p)) {
                ok = false;
            }
        }
        return true;
    }
    return false;
}

// 0x80035684
bool GroupLoader::HandleGroup(Node* n, bool& ok) {
    if (n->IsGroup()) {
        Group* g = n->AsGroup();
        GroupIter it = m_groups.find(*g->GetName());
        if (it != m_groups.end()) {
            if (!(*it).second->OnGroup(g)) {
                ok = false;
            }
        }
        return true;
    }
    return false;
}

// 0x800359C8: each child goes to the listener under its name. A child that no listener
// takes fails the load only when the loader has both kinds of listener.
bool GroupLoader::Load(Group* g) {
    bool ok = true;
    if (m_props.empty()) {
        if (m_groups.empty()) {
            return ok;
        }
        for (Node* n = g->FirstChild(); n; n = n->Next()) {
            HandleGroup(n, ok);
        }
    } else if (m_groups.empty()) {
        for (Node* n = g->FirstChild(); n; n = n->Next()) {
            HandleProperty(n, ok);
        }
    } else {
        for (Node* n = g->FirstChild(); n; n = n->Next()) {
            if (!HandleProperty(n, ok) && !HandleGroup(n, ok)) {
                ok = false;
            }
        }
    }
    return ok;
}

}  // namespace IO
}  // namespace Core
}  // namespace PQRS
