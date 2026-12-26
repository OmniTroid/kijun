// expect: exit 7
// [except.ctor]/2: the automatic objects constructed since the try block was entered, in nested blocks,
// and the temporaries of the throwing full-expression (its comma sequences them) are destroyed in the
// reverse order of the completion of their construction; d, after the throw, is never constructed.
extern "C" int putchar(int);
struct T { char c; T(char c) : c(c) { putchar('+'); putchar(c); } ~T() { putchar('-'); putchar(c); } int v() const { return c; } };
int thr(int) { throw 7; }
int main() {
  try {
    T a('a');
    {
      T b('b');
      T c('c');
      int x = (T('t').v(), thr(T('u').v()));
      T d('d');
    }
  } catch (int e) {
    putchar('!');
    return e;
  }
  return 0;
}
