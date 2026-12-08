#ifndef MSL_DETAIL_SHARED_PTR_H
#define MSL_DETAIL_SHARED_PTR_H

#include <cstddef>
#include <msl/typeinfo>
#include <msl/compressed_pair.h>
#include <msl/detail/default_delete.h>

// The reference-counted ownership std::logic_error keeps its message in. The control block classes are named
// as retail's type records spell them out (std::tr1::detail::shared_ptr_deleter_common,
// std::tr1::detail::shared_ptr_deleter<char, std::detail::default_delete<char[]>>); shared_ptr_storage,
// shared_array and its guard are this project's names.
namespace std {
namespace tr1 {
namespace detail {

// The control block: both counts start at one, as retail stores them after allocating the block. release()
// drops a reference and is the library's own, not defined in the headers.
class shared_ptr_deleter_common {
public:
	shared_ptr_deleter_common()
	    : mUses(1)
	    , mWeaks(1)
	{
	}
	virtual ~shared_ptr_deleter_common() { }
	virtual const void* get_deleter(const std::type_info& type) const = 0;
	virtual void dispose()                                            = 0;

	void release();

	long mUses;
	long mWeaks;
};

// The control block of one pointer and the deleter that frees it.
template <typename T, typename Deleter>
class shared_ptr_deleter : public shared_ptr_deleter_common {
public:
	shared_ptr_deleter(T* ptr)
	    : mOwned(ptr)
	{
	}

	const void* get_deleter(const std::type_info& type) const
	{
		if (type == typeid(Deleter)) {
			return &mOwned.second();
		}
		return NULL;
	}
	void dispose() { mOwned.second()(mOwned.first()); }

private:
	std::detail::compressed_pair<T*, Deleter> mOwned;
};

} // namespace detail
} // namespace tr1

namespace detail {

// The pointer and its control block; dropping the reference is all the destructor does.
template <typename T>
class shared_ptr_storage {
public:
	~shared_ptr_storage() throw()
	{
		if (mBlock != NULL) {
			mBlock->release();
		}
	}

	T* get() const { return mPtr; }

protected:
	T* mPtr;
	tr1::detail::shared_ptr_deleter_common* mBlock;
};

// Shared ownership of an array made with new[]. If the control block cannot be allocated, the guard frees the
// array again before the exception leaves the constructor.
template <typename T>
class shared_array : public shared_ptr_storage<T> {
	struct guard {
		guard(T* ptr, default_delete<T[]>& del)
		    : mPtr(ptr)
		    , mDelete(del)
		{
		}
		~guard()
		{
			if (mPtr != NULL) {
				mDelete(mPtr);
			}
		}

		T* mPtr;
		default_delete<T[]>& mDelete;
	};

public:
	explicit shared_array(T* ptr)
	{
		default_delete<T[]> del;
		guard hold(ptr, del);
		this->mPtr   = ptr;
		this->mBlock = new tr1::detail::shared_ptr_deleter<T, default_delete<T[]> >(ptr);
		hold.mPtr    = NULL;
	}
};

} // namespace detail
} // namespace std

#endif
