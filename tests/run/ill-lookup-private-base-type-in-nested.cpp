// expect: ill-formed
// [class.access.base]/5: the private member type T of B is not accessible as a member of D, so its
// use in a class nested in D is ill-formed.
struct B { private: typedef int T; };
struct D : B {
  struct N { T x; };
};
int main() { return 0; }
