// expect: ill-formed
// [class.virtual]/8: the class in the return type of X::get must be an unambiguous base class of the
// class in the overrider's: T has R as a virtual base class through S1 and as a non-virtual one
// through S2, two R subobjects.
struct R { };
struct S1 : virtual R { };
struct S2 : R { };
struct T : S1, S2 { };
struct X { virtual R* get(); };
struct Y : X { T* get() override; };
int main() { return 0; }
