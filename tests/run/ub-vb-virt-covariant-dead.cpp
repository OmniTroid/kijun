// expect: undefined
// [class.virtual]/9, [conv.ptr]/3, [basic.life]/7: the final overrider returns a pointer to an object
// whose lifetime has ended; its conversion to the selected function's return type, a pointer to a
// virtual base class, is undefined.
struct R { int r = 1; };
struct T : virtual R { int t = 2; };
struct X { virtual R* get() { return nullptr; } };
struct Y : X { T* get() override { T t; return f(&t); } T* f(T* p) { return p; } };
int main() { Y y; X* px = &y; R* p = px->get(); return p ? 0 : 1; }
