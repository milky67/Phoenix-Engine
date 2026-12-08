#include "TestHarness.hpp"

#include "phoenix/core/Json.hpp"

using namespace phx;

TEST_CASE("json/parse primitives") {
    std::string error;
    auto doc = Json::parse(R"({"name":"phoenix","version":1.5,"enabled":true,"tags":["a","b"],"nothing":null})", &error);
    CHECK_MSG(doc.has_value(), error);
    CHECK_EQ((*doc)["name"].asString(), std::string("phoenix"));
    CHECK_NEAR((*doc)["version"].asNumber(), 1.5, 1e-9);
    CHECK((*doc)["enabled"].asBool());
    CHECK_EQ((*doc)["tags"].size(), usize{2});
    CHECK_EQ((*doc)["tags"].at(1).asString(), std::string("b"));
    CHECK((*doc)["nothing"].isNull());
    CHECK((*doc)["missing"].isNull());
}

TEST_CASE("json/roundtrip") {
    Json root;
    root["project"] = "Phoenix";
    root["entities"] = Json::Array{Json(1), Json(2), Json(3)};
    root["nested"]["flag"] = false;
    root["nested"]["scale"] = 0.25;
    const std::string text = root.dump();
    std::string error;
    auto parsed = Json::parse(text, &error);
    CHECK_MSG(parsed.has_value(), error);
    CHECK(*parsed == root);
}

TEST_CASE("json/escapes and unicode") {
    std::string error;
    auto doc = Json::parse(R"({"text":"line\nbreak\t\"quoted\" \\ \u00e9"})", &error);
    CHECK_MSG(doc.has_value(), error);
    CHECK_EQ((*doc)["text"].asString(), std::string("line\nbreak\t\"quoted\" \\ \xC3\xA9"));

    Json again;
    again["text"] = "line\nbreak\t\"quoted\" \\";
    auto reparsed = Json::parse(again.dump(), &error);
    CHECK_MSG(reparsed.has_value(), error);
    CHECK(*reparsed == again);
}

TEST_CASE("json/rejects malformed") {
    std::string error;
    CHECK(!Json::parse("{\"a\": }", &error).has_value());
    CHECK(!error.empty());
    CHECK(!Json::parse("[1, 2", &error).has_value());
    CHECK(!Json::parse("tru", &error).has_value());
    CHECK(!Json::parse("{} garbage", &error).has_value());
}

TEST_CASE("json/object ordering is stable") {
    Json obj;
    obj["z"] = 1;
    obj["a"] = 2;
    obj["m"] = 3;
    const std::string text = obj.dump(0);
    CHECK_EQ(text, std::string("{\"a\":2,\"m\":3,\"z\":1}"));
}
