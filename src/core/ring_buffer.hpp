#ifndef CORE_RING_BUFFER_HPP
#define CORE_RING_BUFFER_HPP

namespace ef::core
{

template <typename T, std::size_t Capacity> class RingBuffer
{
  public:
    class Writer // non copiable ; constructeur privé (seul RingBuffer le crée)
    {
      public:
        [[nodiscard]] bool push(const T& item); // false si plein, rien n'est écrasé
    };
    class Reader // non copiable ; constructeur privé
    {
      public:
        [[nodiscard]] std::size_t size() const;
        [[nodiscard]] T peek(std::size_t offset) const; // précondition : offset < size()
        void discard(std::size_t count); // retire les count plus anciens (au plus size())
        void discard_all();              // vide : index de lecture ← index d'écriture
    };

    RingBuffer(); // non copiable
    [[nodiscard]] Writer& writer();
    [[nodiscard]] Reader& reader();
    [[nodiscard]] static constexpr std::size_t capacity();
    [[nodiscard]] std::size_t high_watermark() const;
};

} // namespace ef::core

#endif /* CORE_RING_BUFFER_HPP */