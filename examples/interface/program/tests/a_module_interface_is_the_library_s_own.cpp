// A library whose interface is modules is used by those modules, of the same names (openkal-image
// docs/interface.md): what they export, and nothing of what they keep.
import std;
import verse;
import verse.metre;
import saying;
import mcpplibs.mtest;

using namespace mcpplibs::mtest;

UTest values{"a structure of a partition is each side's own", [] {
    verse::word w{ "shall I", 3 };
    expect(verse::upper(w) == "SHALL I");
    const verse::line line("shall I  compare thee");
    expect(line.words() == 4 && line.at(2).letters == "compare" && line.at(2).at == 9);
    expect(line.text() == "shall I  compare thee" && verse::longest == 120);
}};

UTest kept{"a function that uses what its module keeps is the library's", [] {
    expect(verse::line("to be or not").heaviest() == 5);
}};

UTest templated{"a template of a module is made by the program", [] {
    expect(verse::count_if(verse::line("to be or not to be"), [](const verse::word& w) { return w.letters == "be"; }) == 2);
}};

UTest calls{"a stream and a function are the program's", [] {
    std::istringstream text("a summer's day\nmore lovely\nand more temperate\n");
    std::vector<std::size_t> words;
    const int before = verse::read_so_far;
    expect(verse::read(text, [&](const verse::line& l) { words.push_back(l.words()); return words.size() < 2; }) == 1);
    expect(words == std::vector<std::size_t>{ 3, 2 } && verse::read_so_far == before + 1);
    std::string rest;
    expect(std::getline(text, rest) && rest == "and more temperate");
}};

UTest thrown{"an exception that a module exports", [] {
    try {
        (void)verse::line("short").at(3);
        fail("no word, and no exception");
    } catch (const std::runtime_error& e) {
        const auto* own = dynamic_cast<const verse::error*>(&e);
        expect(fatal(own != nullptr)) << e.what();
        expect(own->column() == 5 && std::string(own->what()) == "no such word");
    }
}};

UTest second{"a module that imports the other", [] {
    const auto feet = verse::metre::scan(verse::line("rough winds"));
    expect(feet.size() == 2 && feet[0].stressed == 2 && feet[0].light == 3 && feet[1].length() == 5);
    const auto sum = verse::metre::reader::named("summing");
    expect(sum->name() == "summing" && sum->next({ "do" }).length() == 2 && sum->next({ "shake" }).length() == 7);
    try {
        verse::metre::reader::named("none");
        fail("no reader, and no exception");
    } catch (const std::invalid_argument& e) {
        expect(std::string(e.what()) == "no reader is called none");
    }
}};

UTest functions{"a library of functions alone, and what one of them throws", [] {
    expect(saying::joined({ "all", "is", "well" }) == "all is well");
    try {
        saying::refuse("not so");
        fail("no exception");
    } catch (const std::invalid_argument& e) {
        expect(std::string(e.what()) == "not so");
    }
}};
