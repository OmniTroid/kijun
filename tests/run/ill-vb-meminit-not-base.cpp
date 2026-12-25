// expect: ill-formed
// [class.base.init]/2: a mem-initializer-id names the class, a direct non-static data member, a
// direct base class or a virtual base class: W is a non-virtual base class of a virtual base class
struct W { W() { } };
struct V : W { };
struct D : virtual V { D() : W() { } };
int main() { D d; return 0; }
