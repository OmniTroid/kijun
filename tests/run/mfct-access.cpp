// expect: exit 15
// Access: members can name private members, also of another object of the class, and
// private member functions; a class's public functions are called from outside
// ([class.access.general]/1)
class Account {
  int balance;
  int fee() const { return 1; }
  void take(int k) { balance -= k + fee(); }
public:
  void open(int k) { balance = k; }
  int get() const { return balance; }
  void transferTo(Account& other, int k) { take(k); other.balance += k; }
  bool richer(const Account& o) const { return balance > o.balance; }
};
int main() {
  int r = 0;
  Account a, b;
  a.open(100);
  b.open(5);
  if (a.get() == 100) r += 1;
  a.transferTo(b, 10);
  if (a.get() == 89 && b.get() == 15) r += 2;
  if (a.richer(b) && !b.richer(a)) r += 4;
  Account c = a;     // the implicit copy constructor copies the private member
  if (c.get() == 89) r += 8;
  return r;
}
