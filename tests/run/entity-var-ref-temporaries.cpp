// expect: exit 0
// A reference with static or automatic storage duration bound to a temporary extends its lifetime
// to the reference's ([class.temporary]/6): the temporary is an object with an ID of its own, not a
// variable, created before the reference's initialization completes, among the variables declared
// before and after it. Objects with static storage duration are destroyed in the reverse order of
// the completion of their initialization ([basic.start.term]/3), those of a block at its exit in the
// reverse order of their construction ([stmt.dcl]/2, [class.temporary]/8).
extern "C" int putchar(int);
struct N {
  char c;
  N(char x) : c(x) { putchar(x); }
  ~N() {
    putchar('~');
    putchar(c);
  }
};
N a('a');
const N& r = N('r');
N b('b');
const int& k = 4;
int main() {
  N c('c');
  const N& s = N('s');
  N d('d');
  const int& j = k + 1;
  putchar('|');
  putchar(r.c);
  putchar(s.c);
  putchar('0' + j);
  putchar('|');
  return 0;
}
