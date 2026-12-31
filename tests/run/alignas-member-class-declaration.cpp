// expect: exit 0
// [dcl.align]/6, [dcl.type.elab]/2 (S79; S77 stopped): a member class declared with an alignment-specifier and defined later
// with an equivalent one, in its class and outside it; [I] alignas(0) alone counts as no alignment-specifier (S77's)
struct T {
  struct alignas(8) S;
  struct alignas(8) S { char c; };
  struct alignas(32) V;
  struct W;
  static constexpr int n = 4;
  struct alignas(n) Y;
  struct alignas(4) Y { char c; };
};
struct alignas(32) T::V { char c; };
struct T::W { char c; };
int main() { return sizeof(T::S) - 8 + sizeof(T::V) - 32 + sizeof(T::W) - 1 + alignof(T::Y) - 4; }
