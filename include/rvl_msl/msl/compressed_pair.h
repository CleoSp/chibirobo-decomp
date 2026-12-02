#ifndef MSL_COMPRESSED_PAIR_H
#define MSL_COMPRESSED_PAIR_H

namespace std {
namespace detail {

// A value kept together with an empty class object (an allocator, a deleter). The empty class is a base, so
// the pair takes the room of the value alone: retail's shared_ptr_deleter is 0x10 bytes and hands out its
// deleter at the address of its pointer. Both pairs of this game have an empty second member. The library's
// own name for this class is not in the game's symbols.
template <typename T1, typename T2>
class compressed_pair : private T2 {
public:
	compressed_pair() { }
	compressed_pair(T1 value)
	    : mValue(value)
	{
	}

	T1& first() { return mValue; }
	const T1& first() const { return mValue; }
	T2& second() { return *this; }
	const T2& second() const { return *this; }

private:
	T1 mValue;
};

} // namespace detail
} // namespace std

#endif
