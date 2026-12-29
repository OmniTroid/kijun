// expect: ill-formed
// [dcl.init.general]/7, [dcl.constexpr]/6: `constexpr A v1;` default-initializes a const object of a class that is not
// const-default-constructible (its anonymous union member's type is a union none of whose variant members has a default
// member initializer); [intro.object]/12's example calls it "OK, no constituent values" (candidate Core issue, S57)
struct A {
  struct X { int i; int j; };
  struct Y { X x1; X x2; };
  union { int i; int arr[4]; Y y; };
};
constexpr A v1;
int main() { return 0; }
