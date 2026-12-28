// Template instances first emitted in the block TU: the block model reference
// (Block +0x34), the 8-byte element vector (Block +0x40) and a BlockData assignment.
#include "blocks.h"

template <class T>
Ref<T>::Ref() : m_p(0) {}

template <class T>
Ref<T>::Ref(T* p, bool addRef) : m_p(p) {
    if (addRef) {
        AddRef();
    }
}

template <class T>
Ref<T>::~Ref() {
    Release();
}

template <class T>
void Ref<T>::Release() {
    if (m_p) {
        m_p->Release();
    }
}

template <class T>
void Ref<T>::AddRef() {
    if (m_p) {
        m_p->AddRef();
    }
}

template <class T>
void Ref<T>::Swap(Ref& o) {
    T* p = m_p;
    m_p = o.m_p;
    o.m_p = p;
}

template <class T>
Ref<T>& Ref<T>::operator=(T* p) {
    Ref tmp(p, true);
    tmp.Swap(*this);
    return *this;
}

template <class T>
Ref<T>& Ref<T>::operator=(const Ref& o) {
    Ref tmp(o);
    tmp.Swap(*this);
    return *this;
}

template <class T>
bool Ref<T>::IsValid() const {
    return m_p != 0;
}

// 0x8015EF14, 0x8015FDE4, 0x8015EE30, 0x8015EE84, 0x8015FE20, 0x8015FDD0, 0x8015FD80
template Ref<PQRS::BlockModelRef>::Ref();
template Ref<PQRS::BlockModelRef>::Ref(PQRS::BlockModelRef*, bool);
template Ref<PQRS::BlockModelRef>::~Ref();
template void Ref<PQRS::BlockModelRef>::Release();
template void Ref<PQRS::BlockModelRef>::AddRef();
template void Ref<PQRS::BlockModelRef>::Swap(Ref<PQRS::BlockModelRef>&);
template Ref<PQRS::BlockModelRef>& Ref<PQRS::BlockModelRef>::operator=(PQRS::BlockModelRef*);
// 0x8015FA18
template Ref<PQRS::BlockData>& Ref<PQRS::BlockData>::operator=(const Ref<PQRS::BlockData>&);

namespace eastl {

template <class T, class A>
VectorBase<T, A>::VectorBase() : mpBegin(0), mpEnd(0), mpCapacity(0), mAllocator("EASTL vector") {}

template <class T, class A>
VectorBase<T, A>::~VectorBase() {
    if (mpBegin) {
        mAllocator.deallocate(mpBegin, (mpCapacity - mpBegin) * sizeof(T));
    }
}

template <class T, class A>
vector<T, A>::vector() {}

template <class T, class A>
vector<T, A>::~vector() {
    this->DestroyValues(this->mpBegin, this->mpEnd);
}

// 0x8015EEC8, 0x8015EDB8, 0x8015EE98, 0x8015ED50
template VectorBase<PQRS::Element8, PQRS::Allocator>::VectorBase();
template VectorBase<PQRS::Element8, PQRS::Allocator>::~VectorBase();
template vector<PQRS::Element8, PQRS::Allocator>::vector();
template vector<PQRS::Element8, PQRS::Allocator>::~vector();

}  // namespace eastl
