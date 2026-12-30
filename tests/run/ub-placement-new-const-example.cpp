// expect: undefined
// [basic.life]/12's example: creating an object within the storage a const complete object with static storage duration
// used to occupy before its lifetime ended
#include <new>
struct B {
  B() {}
  ~B() {}
};
const B b;
void h() {
  b.~B();
  new (const_cast<B*>(&b)) const B;     // undefined behavior
}
int main() { h(); return 0; }
