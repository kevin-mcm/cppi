template <class T>
struct Box {
    T value;
};
template <class T>
int fill(T t) {
    Box<T> next;
    return fill(next);
}
template <int N>
auto count() {
    return count<N + 1>() + 1;
}
template <class T>
struct Nest {
    Nest<Nest<T>>* inner;
    int go() {
        Nest<Nest<T>> n;
        return n.go();
    }
};
int main() {
    Nest<int> n;
    std::cout << fill(1) << count<0>() << n.go();
}
