// expect: exit 3
// Objects with static storage duration are destroyed after main returns, in the reverse order
// of their initialization ([basic.start.term]/1, /3); the destructor sees `this` and calls
// member functions ([class.cdtor])
extern "C" int putchar(int);
struct Note {
  char c;
  Note(char x) : c(x) {}
  void say() const { putchar(c); }
  ~Note() { putchar('~'); this->say(); }
};
Note first('1');
Note second('2');
int main() {
  Note local('L');
  putchar('m');
  return 3;
}
