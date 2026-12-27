// expect: exit 5
// [dcl.type.cv]/4: a const object is protected during its lifetime, which for an aggregate begins when its
// initialization is complete ([basic.life]/2); [I] a member of a const aggregate modified during the aggregate
// initialization of a later member is not modified during the lifetime of the const object (MODEL.md 9.1; catalogue
// const-aggregate-initialization-modification-constant: GCC's constant evaluator rejects this)
struct S { int a; int b; };
int main() {
  const S s = {1, (const_cast<S&>(s).a = 5, 2)};
  return s.a;
}
