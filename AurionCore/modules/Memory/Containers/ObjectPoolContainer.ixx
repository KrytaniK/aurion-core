module;

#include "Aurion/Export.h"

export module Aurion.Memory:ObjectPool;

import :PoolAllocator;
import :Vector;

export namespace Aurion
{
  template <typename T>
  class AURION_API ObjectPool
  {
  public:
    struct Handle
    {
      Handle(ObjectPool<T>* owner, T* value) : m_value(value), m_owner(owner) {};

      // Handles can't be copied
      Handle(const Handle&) = delete;
      Handle& operator=(const Handle&) = delete;

      ~Handle()
      {
        m_value->~T();
        m_owner->Release(m_value);
      };

      T& operator*() noexcept { return *m_value; };
      const T& operator*() const noexcept { return *m_value; };

      T* operator->() noexcept { return m_value; };
      const T* operator->() const noexcept { return m_value; };

      bool operator==(const Handle& other) const { return m_value == other.m_value; };
      bool operator==(const T& other) const { return *m_value == other; };

    private:
      T* m_value = nullptr;
      ObjectPool<T>* m_owner = nullptr;
    };

  public:
    explicit ObjectPool(u32 capacity);
    ~ObjectPool() = default;

    template<typename... Args>
    Handle Acquire(Args&&... args);

    void Release(T* value);

    u32 Size() const noexcept { return m_size; }
    u32 Capacity() const noexcept { return m_capacity; };

    bool IsEmpty() const noexcept { return m_size == 0; }
    bool IsFull() const noexcept { return m_size == m_capacity; }

  private:
    PoolAllocator m_allocator;
    u32 m_size;
    u32 m_capacity;
  };

  template <typename T>
  ObjectPool<T>::ObjectPool(u32 capacity)
    : m_allocator(capacity, sizeof(T), alignof(T)), m_capacity(capacity)
  { }

  template<typename T>
  template<typename... Args>
  ObjectPool<T>::Handle ObjectPool<T>::Acquire(Args&&... args)
  {
    // Attempt to allocate memory for the object
    MemoryAllocation alloc = m_allocator.Allocate();
    if (alloc == nullptr) return Handle(nullptr, nullptr);

    // Create the object in-place, if possible
    new (alloc) T(static_cast<Args&&>(args)...);

    // Then return a handle to it
    m_size++;
    return Handle(this, static_cast<T*>(alloc));
  }

  template <typename T>
  void ObjectPool<T>::Release(T* value)
  {
    m_size--;
    m_allocator.Free(value);
  }
}
