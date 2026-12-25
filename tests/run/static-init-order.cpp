// expect: exit 5
// [basic.start.static]/2: constant initialization happens before any dynamic initialization,
// so `early` reads the constant-initialized `later`. [basic.start.dynamic]/3: dynamic
// initialization of ordered variables in the order of their definitions, static data members
// with the other variables; an inline one (partially-ordered) defined before a variable is
// initialized before it (/3.1). [basic.start.term]/3: destruction in the reverse order, after
// main returns.
extern "C" int putchar(int);
struct Note {
  char c;
  Note(char x) : c(x) { putchar(c); }
  ~Note() { putchar('~'); putchar(c); }
};
struct Holder {
  static Note member;
  inline static Note inl{'1'};
};
int read();
int early = read();
int later = 5;
int read() { return later; }
Note two('2');
Note three('3');
Note Holder::member{'4'};
int main() {
  putchar('m');
  return early;
}
