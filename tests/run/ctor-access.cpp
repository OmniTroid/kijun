// expect: exit 7
// Constructors obey access ([class.access.general]/1, [special]/5): a private constructor is
// used by a member function; a class's private members are initialized by its constructors
class Token {
  int id;
  Token(int i) : id(i) {}
public:
  int get() const { return id; }
  Token next() const { return Token(id + 1); }
  Token() : id(1) {}
};
int main() {
  int r = 0;
  Token t;
  if (t.get() == 1) r += 1;
  Token u = t.next();
  if (u.get() == 2) r += 2;
  if (u.next().next().get() == 4) r += 4;
  return r;
}
