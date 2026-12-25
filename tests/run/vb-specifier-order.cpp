// expect: exit 0
// [class.derived.general]/1: `virtual` before or after the access-specifier; [class.mi]/3: a class
// that is a virtual base by one path and a non-virtual base by another
struct V { int v = 1; };
struct A : public virtual V { };
struct B : virtual private V { public: int get() { return v; } };
class C : virtual V { public: int get() { return v; } };
int main() { A a; B b; C c; return a.v + b.get() + c.get() - 3; }
