// What reads a library's headers or modules and writes its interface, as one module: the program
// `openkal-interface' and the build plugin mcpplibs.openkal-bind are made of it (docs/interface.md).
export module openkal.interface;

export import openkal.interface.c;
export import openkal.interface.cxx;
export import openkal.interface.image;
export import openkal.interface.reader;
export import openkal.interface.result;
export import openkal.interface.run;
export import openkal.interface.units;
