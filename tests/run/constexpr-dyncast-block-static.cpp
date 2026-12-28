// expect: exit 0
// [basic.start.static]/2, [stmt.dcl]/3: a block variable with static storage duration initialized by a dynamic_cast of a
// pointer into a constexpr object with static storage duration is constant-initialized (S50)
struct B { virtual void g() const {} int b = 1; };
struct D : B { int x = 3; };
constexpr D d{};
const void* get() {
  constexpr const B* pb = &d;
  static const void* v = dynamic_cast<const void*>(pb);
  static const D* q = dynamic_cast<const D*>(pb);
  return v == q ? v : nullptr;
}
int main() { return get() == &d ? 0 : 1; }
