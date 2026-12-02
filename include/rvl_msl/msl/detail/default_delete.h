#ifndef MSL_DETAIL_DEFAULT_DELETE_H
#define MSL_DETAIL_DEFAULT_DELETE_H

// The deleter shared_ptr.h uses when none is given: delete for one object,
// delete[] for an array, as std::default_delete does.
namespace std {
namespace detail {

template <typename T>
struct default_delete {
	void operator()(T* p) { delete p; }
};

template <typename T>
struct default_delete<T[]> {
	void operator()(T* p) { delete[] p; }
};

} // namespace detail
} // namespace std

#endif
