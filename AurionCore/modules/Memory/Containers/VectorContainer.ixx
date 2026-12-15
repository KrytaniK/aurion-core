module;

#include <Aurion/Export.h>
#include <cassert>
#include <cstring>
#include <type_traits>
#include <cstdlib>
#include <algorithm>
#include <stdexcept>

export module Aurion.Memory:Vector;

import :Interface;
import :LinearAllocator;

export namespace Aurion
{
  constexpr size_t k_vector_min_capacity = 2;

  template <typename T>
  class AURION_API Vector
  {
    static_assert(std::is_default_constructible_v<T>, "Value Type must be default constructible!");

  public:
    explicit Vector(size_t capacity = 0, IMemoryAllocator* allocator = nullptr);

    ~Vector();

    // TODO: Allow copy constructor
    // Copying would leave two vectors owning the same buffer
    Vector(const Vector& other);
    Vector& operator=(const Vector& other);

    void Reserve(size_t amount);
    void Resize(size_t new_capacity);

    [[nodiscard]] size_t Size() const;
    [[nodiscard]] size_t Capacity() const;
    [[nodiscard]] bool IsEmpty() const;
    [[nodiscard]] bool IsFull() const;

    [[nodiscard]] T* Data();

    [[nodiscard]] T& At(const size_t& index);
    [[nodiscard]] const T& At(const size_t& index) const;
    [[nodiscard]] T& Front();
    [[nodiscard]] T& Back();

    T& Push(T& value);
    T& Push(T&& value);

    T& PushBack(const T& value);
    T& PushBack(T&& value);

    template <typename... Args>
    T& Emplace(size_t index, Args&&... args);

    template <typename... Args>
    T& EmplaceBack(Args&&... args);

    void Pop();

    void PopBack();

    // Removes the element at index, shifting later elements left to preserve order.
    //  Returns false if index is out of bounds
    bool Erase(size_t index);

    void Clear();

    // Lowercase by necessity: range-based for looks these names up
    [[nodiscard]] T* begin();
    [[nodiscard]] T* end();
    [[nodiscard]] const T* begin() const;
    [[nodiscard]] const T* end() const;

    T& operator[](size_t index);
    const T& operator[](size_t index) const;

  private:
    // Reallocates internal memory buffer and moves elements into the new buffer, shifted
    //  from the specified index by the specified amount.
    void Reallocate(size_t new_capacity, size_t shift_index = 0, size_t shift_amt = 0);

    // Moves 'count' elements from src into raw memory at dst, leaving src as
    //  raw memory. Ranges may overlap.
    void Relocate(T* dst, T* src, size_t count);

    void Copy(T* dst, T* src, size_t count);

  private:
    IMemoryAllocator* m_allocator;
    T* m_data;
    size_t m_size;
    size_t m_capacity;
  };

  template <typename T>
  Vector<T>::Vector(size_t capacity, IMemoryAllocator* allocator)
    : m_allocator(allocator), m_data(nullptr), m_size(0), m_capacity(0)
  {
    this->Reserve(capacity);
  }

  template <typename T>
  Vector<T>::~Vector()
  {
    if (m_data == nullptr) return;

    // Destroy all live elements
    for (size_t i = 0; i < m_size; ++i)
      m_data[i].~T();

    if (m_allocator)
      m_allocator->Free(m_data);
    else
      free(m_data);
  }

  template <typename T>
  Vector<T>::Vector(const Vector& other)
    : m_allocator(other.m_allocator), m_data(nullptr), m_size(0), m_capacity(0)
  {
    // Reserve enough space for the data
    this->Reserve(other.m_capacity);
    m_capacity = other.m_capacity;

    // Then, copy over all of the data
    this->Copy(m_data, other.m_data, other.m_size);
    m_size = other.m_size;
  }

  template <typename T>
  Vector<T>& Vector<T>::operator=(const Vector& other)
  {
    if (this == &other) return *this;

    m_allocator = other.m_allocator;

    // If this vector doesn't have enough space,
    //  allocate enough space
    if (m_capacity < other.m_capacity)
    {
      this->Reserve(other.m_capacity);
      m_capacity = other.m_capacity;
    }


    // Then, copy over all of the data
    this->Copy(m_data, other.m_data, other.m_size);
    m_size = other.m_size;

    return *this;
  }

  template <typename T>
  void Vector<T>::Reserve(size_t amount)
  {
    if (amount <= m_capacity) return;

    this->Reallocate(amount);
  }

  template <typename T>
  void Vector<T>::Resize(size_t new_capacity)
  {
    // If the new capacity would cause truncation, do so
    if (new_capacity < m_size)
    {
      while (m_size > new_capacity)
        this->PopBack();

      return;
    }

    // Otherwise, more memory is required
    this->Reallocate(new_capacity);

    // Default-construct each new element to close the gap
    for (size_t i = m_size; i < new_capacity; i++)
      new (m_data + i) T();

    m_size = new_capacity;
  }

  template <typename T>
  size_t Vector<T>::Size() const
  {
    return m_size;
  }

  template <typename T>
  size_t Vector<T>::Capacity() const
  {
    return m_capacity;
  }

  template <typename T>
  bool Vector<T>::IsEmpty() const
  {
    return m_size == 0;
  }

  template <typename T>
  bool Vector<T>::IsFull() const
  {
    return (m_data == nullptr) || (m_size == m_capacity);
  }

  template <typename T>
  T* Vector<T>::Data()
  {
    return m_data;
  }

  template <typename T>
  T& Vector<T>::At(const size_t& index)
  {
    if (index >= m_size)
      throw std::runtime_error("[Vector] Index out of bounds!");

    return m_data[index];
  }

  template <typename T>
  const T& Vector<T>::At(const size_t& index) const
  {
    if (index >= m_size)
      throw std::runtime_error("[Vector] Index out of bounds!");

    return m_data[index];
  }

  template <typename T>
  T& Vector<T>::Front()
  {
    return m_data[0];
  }

  template <typename T>
  T& Vector<T>::Back()
  {
    return m_data[m_size == 0 ? 0 : m_size - 1];
  }

  template <typename T>
  T& Vector<T>::Push(T& value)
  {
    // Reallocate if full, shift elements otherwise
    if (IsFull())
      this->Reallocate(m_capacity > 0 ? m_capacity * 2 : k_vector_min_capacity, 0, 1);
    else
      this->Relocate(m_data + 1, m_data, m_size);

    // Move the copied object into the new memory
    new (m_data) T(value);
    m_size++;

    // and return a reference to it
    return m_data[0];
  }

  template <typename T>
  T& Vector<T>::Push(T&& value)
  {
    // Reallocate if full, shift elements otherwise
    if (IsFull())
      this->Reallocate(m_capacity > 0 ? m_capacity * 2 : k_vector_min_capacity, 0, 1);
    else
      this->Relocate(m_data + 1, m_data, m_size);

    // Move the object into the new memory
    new (m_data) T(static_cast<T&&>(value));
    m_size++;

    // and return a reference to it
    return m_data[0];
  }

  template <typename T>
  T& Vector<T>::PushBack(const T& value)
  {
    if (IsFull()) // Resize if full
      this->Reallocate(m_capacity > 0 ? m_capacity * 2 : k_vector_min_capacity);

    // Copy value at the end
    new (m_data + m_size) T(value);
    return m_data[m_size++];
  }

  template <typename T>
  T& Vector<T>::PushBack(T&& value)
  {
    if (IsFull()) // Resize if full
      this->Reallocate(m_capacity > 0 ? m_capacity * 2 : k_vector_min_capacity);

    // Move the object into owned memory
    new (m_data + m_size) T(static_cast<T&&>(value));
    return m_data[m_size++];
  }

  template <typename T>
  template <typename... Args>
  T& Vector<T>::Emplace(size_t index, Args&&... args)
  {
    assert(index <= m_size && "Index Out of Bounds!");

    // Resize if full, and/or shift from specified index
    if (IsFull())
      this->Reallocate(m_capacity > 0 ? m_capacity * 2 : k_vector_min_capacity, index, 1);
    else
      this->Relocate(m_data + index + 1, m_data + index, m_size - index);

    // Then, move the object into the insertion index
    new (m_data + index) T(static_cast<Args&&>(args)...);
    m_size++;

    return m_data[index];
  }

  template <typename T>
  template <typename... Args>
  T& Vector<T>::EmplaceBack(Args&&... args)
  {
    if (IsFull()) // Resize if full
      this->Reallocate(m_capacity > 0 ? m_capacity * 2 : k_vector_min_capacity);

    // Move the object into owned memory
    new (m_data + m_size) T(static_cast<Args&&>(args)...);
    return m_data[m_size++];
  }

  template <typename T>
  void Vector<T>::Pop()
  {
    if (m_size == 0) return;

    // Destroy the first element
    m_data[0].~T();

    // Shift each successive element left by one. The vacated
    //  last slot is left as raw memory
    this->Relocate(m_data, m_data + 1, m_size - 1);
    --m_size;
  }

  template <typename T>
  void Vector<T>::PopBack()
  {
    if (m_size == 0) return;

    // Call destructor on last element
    m_data[--m_size].~T();
  }

  template <typename T>
  bool Vector<T>::Erase(size_t index)
  {
    if (index >= m_size) return false;

    // Destroy the target element
    m_data[index].~T();

    // Shift each following element left by one. The vacated
    //  last slot is left as raw memory
    this->Relocate(m_data + index, m_data + index + 1, m_size - index - 1);
    --m_size;

    return true;
  }

  template <typename T>
  void Vector<T>::Clear()
  {
    // Destroy all elements in 'reverse' order
    for (size_t i = 0; i < m_size; i++)
      m_data[m_size - 1 - i].~T();

    m_size = 0;
  }

  template <typename T>
  T* Vector<T>::begin()
  {
    return m_data;
  }

  template <typename T>
  T* Vector<T>::end()
  {
    return m_data + m_size;
  }

  template <typename T>
  const T* Vector<T>::begin() const
  {
    return m_data;
  }

  template <typename T>
  const T* Vector<T>::end() const
  {
    return m_data + m_size;
  }

  template <typename T>
  T& Vector<T>::operator[](size_t index)
  {
    return m_data[index];
  }

  template <typename T>
  const T& Vector<T>::operator[](size_t index) const
  {
    return m_data[index];
  }

  template <typename T>
  void Vector<T>::Reallocate(size_t new_capacity, size_t shift_index, size_t shift_amt)
  {
    if (new_capacity <= m_capacity) return;

    MemoryAllocation alloc = nullptr;
    if (m_allocator != nullptr)
      alloc = static_cast<T*>(m_allocator->Allocate(sizeof(T) * new_capacity, alignof(T)));

    // If the allocator didn't contain a large-enough block, or wasn't available,
    //  fallback to heap allocation
    if (alloc == nullptr)
    {
      alloc = static_cast<T*>(calloc(new_capacity, sizeof(T)));
      m_allocator = nullptr;
    }

    m_capacity = new_capacity;

    // If there's no data to copy, update the data pointer and return
    if (m_size == 0)
    {
      m_data = static_cast<T*>(alloc);
      return;
    }

    // Otherwise, calculate how much to move before and after the shift index
    size_t left_count = shift_amt == 0 ? 0 : shift_index;
    size_t right_count = m_size - left_count;

    // Move everything from the start, up to the shift index (exclusive)
    if (left_count > 0)
      this->Relocate(static_cast<T*>(alloc), m_data, left_count);

    // Then, move the remaining data, shifted by the specified amount
    this->Relocate(static_cast<T*>(alloc) + left_count + shift_amt, m_data + left_count, right_count);

    // Free the now stale data
    if (m_allocator)
      m_allocator->Free(m_data);
    else
      free(m_data);

    m_data = static_cast<T*>(alloc);
  }

  template <typename T>
  void Vector<T>::Relocate(T* dst, T* src, size_t count)
  {
    // Trivial types can be moved bytewise, no constructors needed
    if constexpr (std::is_trivially_copyable_v<T>)
      memmove(dst, src, count * sizeof(T));
    else if (dst < src) // Shifting left, so iterate forwards
    {
      for (size_t i = 0; i < count; i++)
      {
        new (dst + i) T(static_cast<T&&>(src[i]));
        src[i].~T();
      }
    }
    else if (dst > src) // Shifting right, so iterate backwards
    {
      for (size_t i = count; i > 0; i--)
      {
        new (dst + i - 1) T(static_cast<T&&>(src[i - 1]));
        src[i - 1].~T();
      }
    }
  }

  template <typename T>
  void Vector<T>::Copy(T* dst, T* src, size_t count)
  {
    // Trivial types can be moved bytewise, no constructors needed
    if constexpr (std::is_trivially_copyable_v<T>)
      memmove(dst, src, count * sizeof(T));
    // Otherwise, use each element's copy constructor
    else
      for (size_t i = 0; i < count; i++)
        new (dst + i) T(static_cast<T&>(src[i]));
  }
}
