// expect: ill-formed
// [class.access.virt]/2: through an object of B the call names B::g, which is private, though the
// final overrider D::g is public
class B { virtual int g() { return 10; } };
class D : public B { public: int g() override { return 20; } };
int main() { D d; B& b = d; return b.g(); }
