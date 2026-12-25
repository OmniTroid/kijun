// expect: ill-formed
// [class.virtual]/8: the class in the return type of X::get must be an accessible base class of the
// class in the overrider's: T has R as a private virtual base class.
struct R { };
struct T : private virtual R { };
struct X { virtual R* get(); };
struct Y : X { T* get() override; };
int main() { return 0; }
