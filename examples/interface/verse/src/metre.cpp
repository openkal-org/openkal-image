module verse.metre;

import std;
import verse;

namespace verse::metre {

namespace {

foot of(const word& w) {
    foot f;
    for (const char c : w.letters) (std::string_view("aeiou").contains(c) ? f.stressed : f.light) += 1;
    return f;
}

class plain : public reader {
public:
    std::string name() const override { return "plain"; }
    foot next(const word& w) override { return of(w); }
};

class summing : public reader {
public:
    std::string name() const override { return "summing"; }
    foot next(const word& w) override {
        const auto one = of(w);
        sum.stressed += one.stressed;
        sum.light += one.light;
        return sum;
    }

private:
    foot sum;
};

}  // namespace

reader::~reader() = default;

std::vector<foot> scan(const line& l) {
    std::vector<foot> out;
    for (std::size_t i = 0; i < l.words(); ++i) out.push_back(of(l.at(i)));
    return out;
}

std::unique_ptr<reader> reader::named(const std::string& name) {
    if (name == "plain") return std::make_unique<plain>();
    if (name == "summing") return std::make_unique<summing>();
    throw std::invalid_argument("no reader is called " + name);
}

}  // namespace verse::metre
