// expect: exit 127
// [dcl.type.elab], [basic.scope.pdecl]/3, /7, [class.mem.general]/11: declarations before
// the definition, local classes, a class name hidden by a variable, unnamed classes
struct Later;
Later* keep = nullptr;
struct Later { int v; };
int use(Later* p) { return p->v; }
struct Shadow { int s; };
int Shadow = 3;                  // hides the class name; `struct Shadow` still finds it
struct { int u; } anon = {9};
int main() {
  int r = 0;
  Later l = {4};
  keep = &l;
  if (use(keep) == 4) r += 1;
  struct Shadow sh = {2};
  if (sh.s + Shadow == 5) r += 2;
  struct Local { int a; Local* self; } loc = {6, nullptr};
  loc.self = &loc;
  if (loc.self->self->a == 6) r += 4;
  {
    struct Later { char c; };    // another class, in the block scope
    Later inner = {'z'};
    if (inner.c == 'z' && sizeof(Later) == 1) r += 8;
  }
  if (sizeof(Later) == 4 && anon.u == 9) r += 16;
  class Fwd;
  Fwd* fp = nullptr;
  class Fwd { public: int w; };
  Fwd f = {11};
  fp = &f;
  if (fp->w == 11) r += 32;
  struct Later* lp = &l;
  if (lp == keep) r += 64;
  return r;
}
