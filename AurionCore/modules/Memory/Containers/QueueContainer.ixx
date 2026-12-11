module;

#include "Aurion/Export.h"

#include <cstdlib>
#include <mutex>
#include <new>

export module Aurion.Memory:Queue;

import :Interface;

export namespace Aurion
{
  // Thread-safe bounded FIFO queue (mutex-guarded).
  // TODO: Replace with lock-free structures (e.g. Chase-Lev deque / Vyukov MPMC).
  template<typename T>
  class AURION_API Queue
  {
  public:
    explicit Queue(size_t capacity, IMemoryAllocator* allocator = nullptr);
    ~Queue();

    Queue(const Queue&) = delete;
    Queue& operator=(const Queue&) = delete;

    template<typename... Args>
    bool Emplace(Args&&... args);

    bool Push(const T& value);
    bool Push(const T&& value);

    bool Pop(T* out = nullptr);

    // NOTE: The returned reference is not protected once this call returns.
    T& Front();

    size_t Size();
    size_t Capacity();

    T* Data();

  private:
    T* m_data;
    IMemoryAllocator* m_allocator;
    size_t m_head;
    size_t m_tail;
    size_t m_capacity;
    std::mutex m_mutex;
  };

  template <typename T>
  Queue<T>::Queue(size_t capacity, IMemoryAllocator* allocator)
    : m_data(nullptr), m_allocator(allocator), m_head(0), m_tail(0), m_capacity(capacity)
  {
    if (capacity == 0) return;

    if (m_allocator != nullptr)
      m_data = static_cast<T*>(m_allocator->Allocate(sizeof(T) * m_capacity, alignof(T)));

    // If the allocator didn't contain a large-enough block, or wasn't available,
    //  fallback to heap allocation
    if (m_data == nullptr)
    {
      m_data = static_cast<T*>(calloc(m_capacity, sizeof(T)));
      m_allocator = nullptr;
    }
  }

  template <typename T>
  Queue<T>::~Queue()
  {
    if (m_data == nullptr) return;

    // No lock: concurrent access during destruction is already undefined
    // Destroy all live elements
    for (size_t i = m_head; i < m_tail; ++i)
      m_data[i % m_capacity].~T();

    // Then free the memory
    if (m_allocator)
      m_allocator->Free(m_data);
    else
      free(m_data);
  }

  template <typename T>
  template <typename ... Args>
  bool Queue<T>::Emplace(Args&&... args)
  {
    if (m_capacity == 0 || !m_data)
      return false;

    std::lock_guard lock(m_mutex);

    // Full-Guard
    if (m_tail - m_head == m_capacity)
      return false;

    // Emplace element
    T* addr = m_data + (m_tail % m_capacity);
    new (addr) T(static_cast<Args&&>(args)...);

    // Bump index
    ++m_tail;
    return true;
  }

  template <typename T>
  bool Queue<T>::Push(const T& value)
  {
    if (m_capacity == 0 || !m_data)
      return false;

    std::lock_guard lock(m_mutex);

    // Full-Guard, check empty status first
    if (m_tail - m_head == m_capacity)
      return false;

    // Copy the element
    T* addr = m_data + (m_tail % m_capacity);
    new (addr) T(value);

    // Bump index
    ++m_tail;
    return true;
  }

  template <typename T>
  bool Queue<T>::Push(const T&& value)
  {
    if (m_capacity == 0 || !m_data)
      return false;

    std::lock_guard lock(m_mutex);

    // Full-Guard, check empty status first
    if (m_tail - m_head == m_capacity)
      return false;

    // Move the element
    T* addr = m_data + (m_tail % m_capacity);
    new (addr) T(value);

    // Bump index
    ++m_tail;
    return true;
  }

  template <typename T>
  bool Queue<T>::Pop(T* out)
  {
    if (m_capacity == 0 || !m_data)
      return false;

    std::lock_guard lock(m_mutex);

    // Empty-Guard, if empty, reset indices (keeps them from growing unbounded)
    if (m_head == m_tail)
    {
      m_head = 0;
      m_tail = 0;
      return false;
    }

    // Get the element at the front of the queue
    T* value = m_data + (m_head % m_capacity);

    // If an out-parameter was provided, move the stored value into it
    if (out)
      *out = static_cast<T&&>(*value);

    // Then destroy the entry
    value->~T();

    // Bump the index. Like the tail, the head is allowed to grow past
    //  the capacity; slots are always addressed modulo capacity.
    ++m_head;
    return true;
  }

  template <typename T>
  T& Queue<T>::Front()
  {
    std::lock_guard lock(m_mutex);
    return m_data[m_head % m_capacity];
  }

  template <typename T>
  size_t Queue<T>::Size()
  {
     if (m_capacity == 0 || !m_data)
      return 0;

    std::lock_guard lock(m_mutex);

    return m_tail - m_head;
  }

  template <typename T>
  size_t Queue<T>::Capacity()
  {
    return m_capacity;
  }

  template <typename T>
  T* Queue<T>::Data()
  {
    return m_data;
  }
}
