#include <catch2/catch_test_macros.hpp>

#include "Args.h"

using riff::cli::EvaluateArgs;
using riff::cli::GenerateArgs;
using riff::cli::parseEvaluateArgs;
using riff::cli::parseGenerateArgs;

namespace
{
bool parse (std::vector<std::string> a, GenerateArgs& g, std::string& e) { return parseGenerateArgs (a, g, e); }
}

TEST_CASE ("erzeugen args: defaults", "[cli]")
{
    GenerateArgs g;
    std::string e;
    REQUIRE (parse ({ "Metal", "Band" }, g, e));
    CHECK (g.genre == "Metal");
    CHECK (g.band == "Band");
    CHECK (g.profile == "privat/profile/profil.json");
    CHECK (g.target == "privat/erzeugt");
    CHECK (g.count == 1);
    CHECK (g.seed == 1);
    CHECK (g.signature == 1.0);
    CHECK (g.distance == 0.0);
    CHECK (g.type == -1);
    CHECK (g.unlock.empty());
    CHECK (g.maxCopy == 5);
}

TEST_CASE ("erzeugen args: every option", "[cli]")
{
    GenerateArgs g;
    std::string e;
    REQUIRE (parse ({ "--profil", "a b/p.json", "G", "--ziel", "out", "B", "--anzahl", "3", "--seed", "42", "--staerke", "1.5",
                      "--abstand", "0.25", "--art", "2", "--frei", "technik:t,dauer:16T", "--kopie", "7" },
                    g, e));
    CHECK (g.genre == "G");
    CHECK (g.band == "B");
    CHECK (g.profile == "a b/p.json");
    CHECK (g.target == "out");
    CHECK (g.count == 3);
    CHECK (g.seed == 42);
    CHECK (g.signature == 1.5);
    CHECK (g.distance == 0.25);
    CHECK (g.type == 2);
    REQUIRE (g.unlock.size() == 2);
    CHECK (g.unlock[0] == "technik:t");
    CHECK (g.unlock[1] == "dauer:16T");
    CHECK (g.maxCopy == 7);
}

TEST_CASE ("erzeugen args: bad values name the option", "[cli]")
{
    const std::vector<std::pair<std::vector<std::string>, std::string>> bad = {
        { { "--anzahl", "x" }, "--anzahl" },   { { "--anzahl", "0" }, "--anzahl" },     { { "--anzahl", "101" }, "--anzahl" },
        { { "--seed", "-1" }, "--seed" },      { { "--staerke", "2.5" }, "--staerke" }, { { "--staerke", "abc" }, "--staerke" },
        { { "--abstand", "1.1" }, "--abstand" }, { { "--abstand", "-0.1" }, "--abstand" }, { { "--art", "-3" }, "--art" },
        { { "--kopie", "0" }, "--kopie" },     { { "--frei", "," }, "--frei" },         { { "--anzahl", "2x" }, "--anzahl" } };
    for (const auto& [opts, name] : bad)
    {
        auto a = opts;
        a.insert (a.begin(), { "G", "B" });
        GenerateArgs g;
        std::string e;
        INFO (name);
        CHECK_FALSE (parseGenerateArgs (a, g, e));
        CHECK (e.find (name) != std::string::npos);
    }
}

TEST_CASE ("erzeugen args: unknown option, missing values, missing genre/band", "[cli]")
{
    GenerateArgs g;
    std::string e;
    CHECK_FALSE (parse ({ "G", "B", "--quatsch", "1" }, g, e));
    CHECK (e.find ("--quatsch") != std::string::npos);
    CHECK_FALSE (parse ({ "G", "B", "--seed" }, g, e));
    CHECK (e.find ("--seed") != std::string::npos);
    CHECK_FALSE (parse ({}, g, e));
    CHECK_FALSE (parse ({ "G" }, g, e));
    CHECK (e.find ("Band") != std::string::npos);
    CHECK_FALSE (parse ({ "--seed", "3" }, g, e));
    CHECK_FALSE (parse ({ "G", "B", "C" }, g, e));
}

TEST_CASE ("erzeugen args: boundary values accepted", "[cli]")
{
    GenerateArgs g;
    std::string e;
    REQUIRE (parse ({ "G", "B", "--anzahl", "100", "--staerke", "0", "--abstand", "1", "--seed", "0" }, g, e));
    CHECK (g.count == 100);
    CHECK (g.signature == 0.0);
    CHECK (g.distance == 1.0);
}

TEST_CASE ("bewerten args: defaults and options", "[cli]")
{
    EvaluateArgs a;
    std::string e;
    REQUIRE (parseEvaluateArgs ({}, a, e));
    CHECK (a.corpus == "privat/korpus");
    CHECK (a.target == "privat/bewertung");
    CHECK (a.count == 20);
    CHECK (a.holdOutEvery == 4);
    CHECK (a.signature == 1.0);
    CHECK (a.distance == 0.0);
    CHECK (a.seed == 1);

    REQUIRE (parseEvaluateArgs ({ "k", "--anzahl", "50", "z", "--zurueck", "3", "--staerke", "1.5", "--abstand", "0.5", "--seed", "9" }, a, e));
    CHECK (a.corpus == "k");
    CHECK (a.target == "z");
    CHECK (a.count == 50);
    CHECK (a.holdOutEvery == 3);
    CHECK (a.signature == 1.5);
    CHECK (a.distance == 0.5);
    CHECK (a.seed == 9);
}

TEST_CASE ("bewerten args: bad values name the option", "[cli]")
{
    const std::vector<std::pair<std::vector<std::string>, std::string>> bad = {
        { { "--anzahl", "0" }, "--anzahl" },   { { "--anzahl", "501" }, "--anzahl" },  { { "--zurueck", "1" }, "--zurueck" },
        { { "--zurueck", "21" }, "--zurueck" }, { { "--staerke", "2.1" }, "--staerke" }, { { "--abstand", "1.5" }, "--abstand" },
        { { "--seed", "-2" }, "--seed" },      { { "--seed" }, "--seed" },             { { "--foo", "1" }, "--foo" } };
    for (const auto& [opts, name] : bad)
    {
        EvaluateArgs a;
        std::string e;
        INFO (name);
        CHECK_FALSE (parseEvaluateArgs (opts, a, e));
        CHECK (e.find (name) != std::string::npos);
    }
    EvaluateArgs a;
    std::string e;
    CHECK_FALSE (parseEvaluateArgs ({ "a", "b", "c" }, a, e));
}
