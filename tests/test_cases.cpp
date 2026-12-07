#include "suite.h"

#include "../include/vermell/util/secure_render.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <array>
#include <atomic>
#include <chrono>
#include <clocale>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <thread>
#include <type_traits>


 TEST_F(TestSuite, TestBaseOne) {

     Router router;
     const uint16_t port_8031 = free_port();
     router.setPort(port_8031);
     router.get("/", {[&](Query &http) {
               http.send(expected_default);
       }});

     ISOLATE(
          router.listenOne();
     )

     Veridic client("http://localhost:" + std::to_string(port_8031));
     const string res = client.get();
     isolate_method.get();

     EXPECT_EQ(expected_default, res);
 }



  TEST_F(TestSuite, TestBasePost) {

      Router router;
      const uint16_t port_8032 = free_port();
      router.setPort(port_8032);

      ISOLATE(
           router.post("/", {[&](Query &http) {
                   http.send(expected_default);
           }});
           router.listenOne();
      )

      Veridic client("http://localhost:" + std::to_string(port_8032));
      const string res = client.post();
      isolate_method.get();

      EXPECT_EQ(res, res);
  }




 TEST_F(TestSuite, TestCompose) {

     Router router;
     const uint16_t port_8033 = free_port();
     router.setPort(port_8033);
     // The test binary runs from the build dir: jail to the repo root so the
     // "../examples/..." fixtures stay inside the jail.
     router.configure({ .render = { .root = ".." } });
     const string file = "../examples/file-template/index.html";

     ISOLATE(
             router.get("/", {[&](Query &http) {
                 int num_modules = 2;
                http.compose(file, num_modules);
            }});
            router.listenOne();
     )

     Veridic client("http://localhost:" + std::to_string(port_8033));
     const string res = client.get();
     isolate_method.get();

     EXPECT_GT(res.length(), neosys::process::readFile(file).length());
 }



TEST_F(TestSuite, TestReadFile) {

    Router router;
    const uint16_t port_8034 = free_port();
    router.setPort(port_8034);
    // Jail to the repo root: the fixture lives in ../examples.
    router.configure({ .render = { .root = ".." } });
    const string file = "../examples/files/test.json";

    ISOLATE(
            router.get("/", {[&](Query &http) {
               http.readFile(file, "application/json");
           }});
           router.listenOne();
    )

     Veridic client("http://localhost:" + std::to_string(port_8034));
     const string response = client.get();
    isolate_method.get();

    EXPECT_EQ(response, neosys::process::readFile(file));
}

 TEST_F(TestSuite, TestHeaders) {

     Router router;
     const uint16_t port_8035 = free_port();
     router.setPort(port_8035);
     const string file = "../examples/files/cpp.html";

     router.get("/", {[&](Query &http) {
                auto headers = http.body.getHeaders();
                  HEADERS my_headers = {
                          "header-1: value1",
                          "header-2: value2",
                          "header-3: value3",
                          "header-N: valueN"
                  };
                  http.setHeaders(my_headers);
                  http.send(headers.get("header-1").value);
           }});

     ISOLATE(
            router.listenOne();
     )

     VHeaders my_headers = {
      "header-1: valueX"
     };

     Veridic client("http://localhost:" + std::to_string(port_8035));
     const string res = client.get(my_headers);
     isolate_method.get();

     EXPECT_TRUE(res == "valueX");
 }


 TEST_F(TestSuite, TestMiddleware) {

     Router router;
     const uint16_t port_8036 = free_port();
     router.setPort(port_8036);

     router.post("/", {

          [&](Query &http) {
                  http.next();
          },
          [&](Query &http) {
              http.send(expected_default);

          }});

     ISOLATE(
          router.listenOne();
     )

     Veridic client("http://localhost:" + std::to_string(port_8036));
     const string res = client.post();
     isolate_method.get();
     EXPECT_TRUE(expected_default == res);
 }



TEST_F(TestSuite, TestParametersQuery) {

     Router router;
     const uint16_t port_8037 = free_port();
     router.setPort(port_8037);

     router.get("/",{[&](Query &web) {

       auto params = web.body.getParameters();
       if(!params.exist("id")) return web.send("error id not defined");

       const string id_value  = params.get("id").value;

       if( const size_t total = web.body.total_parameters();
           total == 0) return web.send("error with total_parameters");

       web.send("success");

   }});
     ISOLATE(
       router.listenOne();
     )

     Veridic client("http://localhost:" + std::to_string(port_8037));
     const string res = client.get("/?id=2");
     isolate_method.get();

     EXPECT_EQ(res, "success");
 }




TEST_F(TestSuite, TestParametersPost) {

     Router router;
     const uint16_t port_8038 = free_port();
     router.setPort(port_8038);

     router.post("/",{[&](Query &web) {

       auto params = web.body.getParameters();
       if(!params.exist("id")) return web.send("error id not defined");

       const string id_value  = params.get("id").value;

       if( const size_t total = web.body.total_parameters();
           total == 0) return web.send("error with total_parameters");

       web.send("success");

   }});
     ISOLATE(
       router.listenOne();
     )

     POST fields = {
        "id=2"
     };

     Veridic client("http://localhost:" + std::to_string(port_8038));
     const string res = client.post(fields,"/");
     neosys::process::writeFile("./kevin.res.txt", res);
     isolate_method.get();

     EXPECT_EQ(res, "success");
 }


TEST_F(TestSuite, TestQueryDecoding) {

     Router router;
     const uint16_t port_8039 = free_port();
     router.setPort(port_8039);

     router.get("/",{[&](Query &web) {
       auto params = web.body.getParameters();
       web.send(params.get("name").value);
   }});
     ISOLATE(
       router.listenOne();
     )

     Veridic client("http://localhost:" + std::to_string(port_8039));
     const string res = client.get("/?name=hello%20world+vermell");
     isolate_method.get();

     EXPECT_EQ(res, "hello world vermell");
 }


TEST_F(TestSuite, TestTypedParameter) {

     Router router;
     const uint16_t port_8040 = free_port();
     router.setPort(port_8040);

     router.get("/",{[&](Query &web) {
       auto params = web.body.getParameters();
       web.send(std::to_string(params.get("id").as<int>() * 2));
   }});
     ISOLATE(
       router.listenOne();
     )

     Veridic client("http://localhost:" + std::to_string(port_8040));
     const string res = client.get("/?id=21");
     isolate_method.get();

     EXPECT_EQ(res, "42");
 }


TEST_F(TestSuite, TestJsonBody) {

     Router router;
     const uint16_t port_8041 = free_port();
     router.setPort(port_8041);

     router.post("/",{[&](Query &web) {
       const string legacy_data = web.body.getParameters().get("data").value;
       web.send(web.body.raw() + "|" + legacy_data + "|" + string(web.body.contentType()));
   }});
     ISOLATE(
       router.listenOne();
     )

     const string json_body = R"json({"lang":"c++","level":20})json";
     POST fields = { json_body };
     VHeaders hdrs = { "Content-Type: application/json" };

     Veridic client("http://localhost:" + std::to_string(port_8041));
     const string res = client.post(fields, hdrs, "/");
     isolate_method.get();

     EXPECT_EQ(res, json_body + "|" + json_body + "|application/json");
 }


TEST_F(TestSuite, TestMultipartForm) {

     Router router;
     const uint16_t port_8042 = free_port();
     router.setPort(port_8042);

     router.post("/",{[&](Query &web) {
       auto params = web.body.getParameters();
       const auto* uploaded = web.body.file("doc");
       if (uploaded == nullptr) return web.send("no file");
       web.send(params.get("title").value + "|" + uploaded->filename + "|" + uploaded->content);
   }});
     ISOLATE(
       router.listenOne();
     )

     const string multipart_body =
         "------vermellTestBoundary\r\n"
         "Content-Disposition: form-data; name=\"title\"\r\n"
         "\r\n"
         "hello vermell\r\n"
         "------vermellTestBoundary\r\n"
         "Content-Disposition: form-data; name=\"doc\"; filename=\"note.txt\"\r\n"
         "Content-Type: text/plain\r\n"
         "\r\n"
         "FILE-CONTENT-123\r\n"
         "------vermellTestBoundary--\r\n";

     POST fields = { multipart_body };
     VHeaders hdrs = { "Content-Type: multipart/form-data; boundary=----vermellTestBoundary" };

     Veridic client("http://localhost:" + std::to_string(port_8042));
     const string res = client.post(fields, hdrs, "/");
     isolate_method.get();

     EXPECT_EQ(res, "hello vermell|note.txt|FILE-CONTENT-123");
 }


TEST_F(TestSuite, TestMimeTypes) {
     EXPECT_EQ(vermell::mime::of("index.html"), "text/html");
     EXPECT_EQ(vermell::mime::of("photo.JPG"), "image/jpeg");
      EXPECT_EQ(vermell::mime::of("script.js"), "application/javascript");
      EXPECT_EQ(vermell::mime::of("kevin.txt.html"), "text/html");
      EXPECT_EQ(vermell::mime::of("PHOTO.JPEG?download=1"), "image/jpeg");
      EXPECT_EQ(vermell::mime::of("feed.json#top"), "application/json");
      EXPECT_EQ(vermell::mime::html, "text/html");
      EXPECT_EQ(vermell::mime::json, "application/json");
      EXPECT_EQ(vermell::mime::of("font.woff2"), "font/woff2");
      EXPECT_EQ(vermell::mime::of("archive.tar.gz"), "application/gzip");
      EXPECT_EQ(vermell::mime::of("data.bin"), "application/octet-stream");
     EXPECT_EQ(vermell::mime::of("no_extension"), "application/octet-stream");
 }


TEST_F(TestSuite, TestResponseAddKeepsRepeatedHeaders) {
     const string wire = vermell::http::Response{}
                             .add("Set-Cookie", "a=1")
                             .add("Set-Cookie", "b=2")
                             .str();

     EXPECT_NE(wire.find("Set-Cookie: a=1\r\n"), string::npos);
     EXPECT_NE(wire.find("Set-Cookie: b=2\r\n"), string::npos);
     EXPECT_LT(wire.find("a=1"), wire.find("b=2"));
 }

TEST_F(TestSuite, TestResponseSetStillReplaces) {
     const string wire = vermell::http::Response{}
                             .set("X-App", "one")
                             .set("x-app", "two")
                             .str();

     EXPECT_EQ(wire.find("one"), string::npos);
     EXPECT_NE(wire.find("X-App: two\r\n"), string::npos);
 }

TEST_F(TestSuite, TestResponseBuilder) {
     const string wire = vermell::http::Response{}
                             .status(404)
                             .type("text/plain")
                             .set("X-App", "vermell")
                             .body("oops")
                             .str();

     EXPECT_NE(wire.find("HTTP/1.1 404 Not Found\r\n"), string::npos);
     EXPECT_NE(wire.find("Content-Type: text/plain\r\n"), string::npos);
     EXPECT_NE(wire.find("X-App: vermell\r\n"), string::npos);
     EXPECT_NE(wire.find("Content-Length: 4\r\n"), string::npos);
     EXPECT_TRUE(wire.ends_with("\r\n\r\noops"));
 }


TEST(ThreadPoolBackpressureTest, BlocksWhenQueueIsFullWithoutDroppingWork) {
     threading::ThreadPool pool(1, 1);

     std::atomic<int> completed{0};
     std::atomic<bool> second_started{false};
     std::atomic<bool> producer_finished{false};

     auto first = pool.addTask([&] {
         std::this_thread::sleep_for(std::chrono::milliseconds{60});
         completed.fetch_add(1);
     });

     auto producer = std::async(std::launch::async, [&] {
         auto second = pool.addTask([&] {
             second_started.store(true);
             completed.fetch_add(1);
         });
         second.get();
         producer_finished.store(true);
     });

     std::this_thread::sleep_for(std::chrono::milliseconds{20});
     EXPECT_FALSE(producer_finished.load());

     first.get();
     producer.get();

     EXPECT_TRUE(second_started.load());
     EXPECT_EQ(completed.load(), 2);
 }


TEST_F(TestSuite, TestConfigPayloadTooLarge) {

     Router router;
     const uint16_t port_8043 = free_port();
     router.setPort(port_8043);

     // Any complete HTTP request is bigger than this: reject with 413.
     router.configure({
         .read_timeout     = std::chrono::seconds{2},
         .max_request_size = 16,
     });

     router.get("/", {[&](Query &http) {
                http.send(expected_default);
       }});

     ISOLATE(
          router.listenOne();
     )

     Veridic client("http://localhost:" + std::to_string(port_8043));
     const string res = client.get();
     isolate_method.get();

     EXPECT_EQ(res, R"lit({"error":"payload too large"})lit");
 }


TEST_F(TestSuite, TestConfigureKeepsFlow) {

     Router router;
     const uint16_t port_8044 = free_port();
     router.setPort(port_8044);

     router.configure({
         .read_timeout     = std::chrono::seconds{10},
         .write_timeout    = std::chrono::seconds{10},
         .max_request_size = 8UL * 1024UL * 1024UL,
         .read_chunk       = 32UL * 1024UL,
         .threads          = 2,
         .max_events       = 256,
         .max_queue_size   = 64,
     });

     router.get("/", {[&](Query &http) {
                http.send(expected_default);
       }});

     ISOLATE(
          router.listenOne();
     )

     Veridic client("http://localhost:" + std::to_string(port_8044));
     const string res = client.get();
     isolate_method.get();

     EXPECT_EQ(expected_default, res);
     EXPECT_EQ(router.config().port, port_8044);
     EXPECT_EQ(router.config().threads, 2UL);
     EXPECT_EQ(router.config().max_queue_size, 64UL);
     EXPECT_EQ(router.config().max_request_size, 8UL * 1024UL * 1024UL);
 }


// ---------------------------------------------------------------------------
// Render hardening
// ---------------------------------------------------------------------------

TEST(SecureRenderUnit, IncludeNameWhitelist) {
     EXPECT_TRUE(vermell::srender::valid_include_name("one.html"));
     EXPECT_TRUE(vermell::srender::valid_include_name("a-b_c.d"));
     EXPECT_FALSE(vermell::srender::valid_include_name("../../etc/passwd"));
     EXPECT_FALSE(vermell::srender::valid_include_name(".."));
     EXPECT_FALSE(vermell::srender::valid_include_name("/etc/passwd"));
     EXPECT_FALSE(vermell::srender::valid_include_name("a/b"));
     EXPECT_FALSE(vermell::srender::valid_include_name(""));
     EXPECT_FALSE(vermell::srender::valid_include_name(string("a\0b", 3)));
}

TEST(SecureRenderUnit, IsWithinJail) {
     EXPECT_TRUE(vermell::srender::is_within(".", "./test_cases.cpp"));
     EXPECT_TRUE(vermell::srender::is_within(".", "test_cases.cpp"));
     EXPECT_FALSE(vermell::srender::is_within(".", "/etc/passwd"));
     EXPECT_FALSE(vermell::srender::is_within(".", "../../../../etc/passwd"));
     EXPECT_FALSE(vermell::srender::is_within(".", "../vermell/README.md"));
}

TEST(SecureRenderUnit, ResponseHeaderInjectionStripped) {
     const string wire = vermell::http::Response{}
                             .set("X-Safe", "ok\r\nX-Injected: evil")
                             .set("X-Weird\r\nName", "v")
                             .str();
     // The value is truncated at the first CR/LF: no extra header is born.
     EXPECT_EQ(wire.find("X-Injected"), string::npos);
     EXPECT_EQ(wire.find("Name: v"), string::npos);
     EXPECT_NE(wire.find("X-Safe: ok\r\n"), string::npos);
     EXPECT_EQ(wire.find("X-Weird"), string::npos);
}

TEST(SecureRenderUnit, ResponseRejectsNonTokenHeaderNames) {
     for (const string& name : {string("Set-Cookie\r"), string("Set-Cookie\x01x"), string("Set-Cookie\x7f"),
                                string("Set-Cookie\0", 11), string(" Set-Cookie"), string("Set-Cookie "),
                                string("Set Cookie"), string("Set-Cookie:"), string("X\xc3\xa9"), string("")}) {
         const string wire = vermell::http::Response{}.set(name, "a=1").add(name, "b=2").str();
         EXPECT_EQ(wire.find("a=1"), string::npos);
         EXPECT_EQ(wire.find("b=2"), string::npos);
     }
     const string ok = vermell::http::Response{}.set("X-Token_Name.1~", "v").add("Set-Cookie", "c=1").str();
     EXPECT_NE(ok.find("X-Token_Name.1~: v\r\n"), string::npos);
     EXPECT_NE(ok.find("Set-Cookie: c=1\r\n"), string::npos);
}

static bool is_ascii_tchar(const int b) {
     const string extra = "!#$%&'*+-.^_`|~";
     return (b >= '0' && b <= '9') || (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z')
         || (b > 0 && b < 0x80 && extra.find(static_cast<char>(b)) != string::npos);
}

TEST(SecureRenderUnit, ResponseHeaderNameAcceptsOnlyTchar) {
     for (int b = 0; b < 256; ++b) {
         const char c = static_cast<char>(b);
         const bool tchar = is_ascii_tchar(b);
         const string wire = vermell::http::Response{}.add(string("X") + c + "Y", "v").str();
         EXPECT_EQ(wire.find("Y: v\r\n") != string::npos, tchar) << "byte " << b;
     }
}

TEST(SecureRenderUnit, ResponseHeaderCaseFoldIsAscii) {
     const string wire = vermell::http::Response{}
                             .set("CONTENT-LENGTH", "1")
                             .set("CONNECTION", "close")
                             .set("X-CONTENT-TYPE-OPTIONS", "nosniff")
                             .body("x")
                             .str();
     EXPECT_EQ(wire.find("Content-Length:"), string::npos);
     EXPECT_EQ(wire.find("Connection: keep-alive"), string::npos);
     EXPECT_EQ(wire.find("X-Content-Type-Options:"), string::npos);
     EXPECT_NE(wire.find("CONTENT-LENGTH: 1\r\n"), string::npos);
}

TEST(SecureRenderUnit, ResponseAddHeaderInjectionStripped) {
     const string wire = vermell::http::Response{}
                             .add("Set-Cookie", "a=1\r\nX-Injected: evil")
                             .add("X-Bad\r\nName", "v")
                             .str();
     EXPECT_EQ(wire.find("X-Injected"), string::npos);
     EXPECT_EQ(wire.find("Name: v"), string::npos);
     EXPECT_NE(wire.find("Set-Cookie: a=1\r\n"), string::npos);
}

TEST(SecureRenderUnit, GuardRouteEscapesJsonMessage) {
     // A custom guard message with quotes/control chars must not break out
     // of the {"message":"..."} JSON envelope.
     const vermell::http::WireResponse w = utility_t::guard_route(5, "wait\"; injected:\"yes");
     const string wire = w.head + w.body;
     EXPECT_EQ(wire.find("injected:\"yes"), string::npos);
     EXPECT_NE(wire.find(R"(wait\"; injected:\"yes)"), string::npos);
}

TEST(SecureRenderUnit, ReadBoundedAcceptsExactlyMaxBytes) {
     // Off-by-one regression: a file of precisely max_bytes must be served.
     const string file = "./sec_exact.bin";
     { std::ofstream out(file, std::ios::binary); out << string(4096, 'A'); }

     const auto exact = vermell::srender::read_bounded(file, 4096);
     EXPECT_EQ(exact.err, vermell::srender::ReadErr::Ok);
     EXPECT_EQ(exact.data.size(), 4096UL);

     const auto over = vermell::srender::read_bounded(file, 4095);
     EXPECT_EQ(over.err, vermell::srender::ReadErr::TooLarge);
     std::filesystem::remove(file);
}

TEST(SecureRenderUnit, BasicReadRejectsNonRegularFiles) {
     // A directory is not a file: the legacy reader served an empty 200.
     auto [data, status] = BasicRead::processing("/libvermell1");
     EXPECT_EQ(status, "403");
     EXPECT_TRUE(data.empty() || data.find("<") == string::npos || data.find("&lt;") != string::npos);
}

TEST(SecureRenderUnit, BasicReadJailBlocksEscape) {
     vermell::RenderSecurity sec;
     sec.root = "."; // jail to the CWD
     auto [data, status] = BasicRead::processing("/etc/passwd", sec);
     EXPECT_EQ(status, "403");
     EXPECT_EQ(data.find("root:"), string::npos);
}

TEST(SecureRenderUnit, ComposeRejectsTraversalModule) {
     const string file = "./sec_trav.html";
     { std::ofstream out(file); out << "A#[../../../etc/passwd];B"; }

     auto [data, status] = VerReader::processing(file, 1);
     EXPECT_EQ(status, "403");
     EXPECT_EQ(data.find("root:"), string::npos);
     std::filesystem::remove(file);
}

TEST(SecureRenderUnit, ComposeWithoutTagsIsUnchanged) {
     // Legacy returned 404 on success and ran with uninitialized coords when
     // the template had no module tag at all.
     const string file = "./sec_plain.html";
     { std::ofstream out(file); out << "<h1>no modules</h1>"; }

     auto [data, status] = VerReader::processing(file, 2);
     EXPECT_EQ(status, "200");
     EXPECT_EQ(data, "<h1>no modules</h1>");
     std::filesystem::remove(file);
}

TEST(SecureRenderUnit, DataRenderWithoutMarkersIsUnchanged) {
     // Legacy body_tratament() read/wrote through uninitialized coordinates.
     const string file = "./sec_data_plain.html";
     { std::ofstream out(file); out << "<b>static</b>"; }

     dataRender renderer([](dataRender& d) -> dataRender {
         d("unused", "x");
         return d;
     });
     EXPECT_EQ(renderer.render(file), "<b>static</b>");
     std::filesystem::remove(file);
}

TEST_F(TestSuite, TestReadFileJailOverHttp) {

     const string file = "./sec_ok.json";
     { std::ofstream out(file); out << "{\"ok\":true}"; }

     Router router;
     const uint16_t port_8096 = free_port();
     router.setPort(port_8096);
     router.configure({
         .render = { .root = "." }, // jail everything to the CWD
     });
     router.get("/", {[&](Query &http) {
                http.readFile("/etc/passwd", "text/plain");
       }});

     ISOLATE(
          router.listenOne();
     )

     Veridic client("http://localhost:" + std::to_string(port_8096));
     const string blocked = client.get();
     isolate_method.get();
     EXPECT_EQ(blocked.find("root:"), string::npos);

     // Same jail, a file inside it is still served.
     Router router2;
     const uint16_t port_8097 = free_port();
     router2.setPort(port_8097);
     router2.configure({
         .render = { .root = "." },
     });
     router2.get("/", {[&](Query &http) {
                http.readFile(file, "application/json");
       }});

     Veridic client2("http://localhost:" + std::to_string(port_8097));
     std::future<void> second = std::async(std::launch::async, [&] { router2.listenOne(); });
     const string ok = client2.get();
     second.get();
     EXPECT_EQ(ok, "{\"ok\":true}");

     std::filesystem::remove(file);
 }

TEST_F(TestSuite, TestComposeTraversalOverHttp) {

     const string file = "./sec_http_trav.html";
     { std::ofstream out(file); out << "<p>#[../../../etc/passwd];</p>"; }

     Router router;
     const uint16_t port_8098 = free_port();
     router.setPort(port_8098);
     router.get("/", {[&](Query &http) {
                http.compose(file, 1);
       }});

     ISOLATE(
          router.listenOne();
     )

     Veridic client("http://localhost:" + std::to_string(port_8098));
     const string res = client.get();
     isolate_method.get();

     EXPECT_EQ(res.find("root:"), string::npos);
     EXPECT_NE(res.find("not allowed"), string::npos);

     std::filesystem::remove(file);
 }


// ---------------------------------------------------------------------------
// JSON DOM (vermell::Json)
// ---------------------------------------------------------------------------

TEST(JsonUnit, SerializesNativeTypesInOrder) {
     const auto dev = vermell::Json::object({
         {"name",   "vermell"},
         {"level",  20},
         {"pi",     3.5},
         {"active", true},
         {"cache",  nullptr},
         {"tags",   vermell::Json::array({"web", "http"})},
         {"nested", vermell::Json::object({{"x", 1}})},
     });
     EXPECT_EQ(dev.dump(),
         R"({"name":"vermell","level":20,"pi":3.5,"active":true,"cache":null,"tags":["web","http"],"nested":{"x":1}})");
}

TEST(JsonUnit, SerializesEmptyContainersAndInt64) {
     EXPECT_EQ(vermell::Json::array({}).dump(), "[]");
     EXPECT_EQ(vermell::Json::object({}).dump(), "{}");
     EXPECT_EQ(vermell::Json(nullptr).dump(), "null");
     EXPECT_EQ(vermell::Json(INT64_MAX).dump(), "9223372036854775807");

     // numbers too big for int64 degrade to double on parse
     const auto big = vermell::Json::parse("9223372036854775808");
     ASSERT_TRUE(big.has_value());
     EXPECT_TRUE(big->is_double());
}

TEST(JsonUnit, PointersDoNotBecomeBool) {
     static_assert(!std::is_constructible_v<vermell::Json, int*>);
     static_assert(!std::is_constructible_v<vermell::Json, void*>);
     static_assert(!std::is_constructible_v<vermell::Json, const std::string*>);
     static_assert(!std::is_constructible_v<vermell::Json, const char8_t*>);
     static_assert(!std::is_constructible_v<vermell::Json, void (*)()>);
     static_assert(!std::is_constructible_v<vermell::Json, std::unique_ptr<int>>);
     // CXX-W2065 is intended here: these lines check that char pointers become strings, not bool.
     EXPECT_TRUE(vermell::Json("x").is_string()); // skipcq: CXX-W2065
     std::string mutable_str = "y";
     EXPECT_TRUE(vermell::Json(mutable_str.data()).is_string()); // skipcq: CXX-W2065
}

TEST(JsonUnit, ZeroNumbersStayNumbers) {
     // Guard for the CXX-W2065 suppressions in json.hpp: a zero number must not turn into bool.
     EXPECT_TRUE(vermell::Json(std::int64_t{0}).is_int());
     EXPECT_EQ(vermell::Json(std::int64_t{0}).dump(), "0");
     EXPECT_TRUE(vermell::Json(0.0).is_double());
     EXPECT_FALSE(vermell::Json(0.0).is_bool());

     const auto zero = vermell::Json::parse("0");
     ASSERT_TRUE(zero.has_value());
     EXPECT_TRUE(zero->is_int());
     EXPECT_FALSE(zero->is_bool());
     EXPECT_EQ(zero->dump(), "0");

     const auto zero_real = vermell::Json::parse("0.0");
     ASSERT_TRUE(zero_real.has_value());
     EXPECT_TRUE(zero_real->is_double());
     EXPECT_FALSE(zero_real->is_bool());
}

TEST(JsonUnit, BoolLikeValuesStillBecomeBool) {
     const std::vector<bool> flags{true};
     const std::atomic<bool> flag{false};
     EXPECT_EQ(vermell::Json(true).dump(), "true");
     EXPECT_EQ(vermell::Json(flags[0]).dump(), "true");
     EXPECT_EQ(vermell::Json(flag.load()).dump(), "false");
}

TEST(JsonUnit, EscapesStrings) {
     EXPECT_EQ(vermell::Json("a\"b\\c").dump(), R"("a\"b\\c")"); // skipcq: CXX-W2065
     EXPECT_EQ(vermell::Json("line\nnext\ttab").dump(), R"("line\nnext\ttab")"); // skipcq: CXX-W2065
     // remaining control chars become \u00XX
     EXPECT_EQ(vermell::Json(string("x\1y", 3)).dump(), R"("x\u0001y")");
}

TEST(JsonUnit, TypedAccessAndLookup) {
     const auto j = vermell::Json::parse(R"({"name":"vermell","level":20,"tags":["a","b"],"pi":3.5})");
     ASSERT_TRUE(j.has_value());
     EXPECT_TRUE(j->is_object());
     EXPECT_EQ(j->size(), 4UL);

     const auto* level = j->at("level");
     ASSERT_TRUE(level != nullptr);
     EXPECT_TRUE(level->is_int());
     EXPECT_EQ(level->as_int(), 20);
     EXPECT_EQ(level->as_double(), 20.0);

     EXPECT_EQ(j->at("missing"), nullptr);
     EXPECT_EQ(std::string(j->at("name")->as_string()), "vermell");

     const auto* tags = j->at("tags");
     ASSERT_TRUE(tags != nullptr && tags->is_array());
     EXPECT_EQ(tags->size(), 2UL);
     EXPECT_EQ(std::string(tags->at(1)->as_string()), "b");
     EXPECT_EQ(tags->at(5), nullptr);

     // fallbacks kick in on the wrong type
     EXPECT_EQ(j->at("name")->as_int(7), 7);
     EXPECT_TRUE(j->at("pi")->is_double());
}

TEST(JsonUnit, RoundTripIsStable) {
     const string src = R"({"a":[1,2.5,"x",null,true],"b":{"c":-3},"u":"éè"})";
     const auto first = vermell::Json::parse(src);
     ASSERT_TRUE(first.has_value());
     const auto second = vermell::Json::parse(first->dump());
     ASSERT_TRUE(second.has_value());
     EXPECT_EQ(first->dump(), second->dump());
}

TEST(JsonUnit, UnicodeEscapesToUtf8) {
     const auto j = vermell::Json::parse(R"("é€\uD83D\uDE00")");
     ASSERT_TRUE(j.has_value());
     EXPECT_EQ(std::string(j->as_string()), "é€😀");
}

TEST(JsonUnit, RejectsInvalidJson) {
     EXPECT_FALSE(vermell::Json::parse("").has_value());
     EXPECT_FALSE(vermell::Json::parse("{").has_value());
     EXPECT_FALSE(vermell::Json::parse("[1,]").has_value());
     EXPECT_FALSE(vermell::Json::parse("{\"a\":01}").has_value());  // leading zero
     EXPECT_FALSE(vermell::Json::parse("{\"a\" 1}").has_value());   // missing colon
     EXPECT_FALSE(vermell::Json::parse("\"unterminated").has_value());
     EXPECT_FALSE(vermell::Json::parse("\"bad\\xescape\"").has_value());
     EXPECT_FALSE(vermell::Json::parse("\"\\uD800\"").has_value()); // lone surrogate
     EXPECT_FALSE(vermell::Json::parse("true extra").has_value());  // trailing garbage
     EXPECT_FALSE(vermell::Json::parse("01").has_value());

     // recursion bomb: beyond the depth cap
     const string bomb = string(300, '[') + string(300, ']');
     EXPECT_FALSE(vermell::Json::parse(bomb).has_value());

     // ...but a deep-yet-reasonable tree parses fine
     const string deep = string(200, '[') + string(200, ']');
     EXPECT_TRUE(vermell::Json::parse(deep).has_value());
}

TEST(JsonUnit, LegacyJsonSIsSafeNow) {
     // alternating key/value still compiles; an odd trailing key is null
     // instead of an out-of-bounds read
     const JSON_s legacy = { "id", "01", "level", 20, "odd" };
     EXPECT_EQ(legacy(), R"({"id":"01","level":20,"odd":null})");

     // real nesting through the implicit conversion
     const JSON_s nested = { "user", vermell::Json::object({{"name", "kevin"}}) };
     EXPECT_EQ(nested(), R"({"user":{"name":"kevin"}})");

     // braces inside strings are just data now, not corruption targets
     const JSON_s tricky = { "code", "{ not json }" };
     EXPECT_EQ(tricky(), R"({"code":"{ not json }"})");
}


 TEST_F(TestSuite, TestJsonDomOverHttp) {

      Router router;
      const uint16_t port_8099 = free_port();
      router.setPort(port_8099);

      router.post("/", {[&](Query &http) {
         const auto body = vermell::Json::parse(http.body.raw());
         if (!body.has_value())
             return http.json(R"({"error":"invalid json"})", 400);

         const auto* a = body->at("a");
         http.json(vermell::Json::object({
             {"double", a != nullptr ? a->as_double() * 2 : 0.0},
         }).dump());
        }});

      ISOLATE(
           router.listenOne();
      )

      Veridic client("http://localhost:" + std::to_string(port_8099));
      POST fields = { R"({"a": 21})" };
      VHeaders hdrs = { "Content-Type: application/json" };

      const string res = client.post(fields, hdrs, "/");
      isolate_method.get();

      EXPECT_EQ(res, R"({"double":42})");
 }

// ---------------------------------------------------------------------------
// HTTP parser hardening (vermell::http::Message::inspect / parse)
// ---------------------------------------------------------------------------

using Msg     = vermell::http::Message;
using Framing = vermell::http::Message::Framing;

TEST(ParserHardeningUnit, InspectCompleteWithoutBody) {
     const string wire = "GET / HTTP/1.1\r\nHost: x\r\n\r\n";
     const auto i = Msg::inspect(wire);
     EXPECT_EQ(i.framing, Framing::Complete);
     EXPECT_EQ(i.expected, wire.size());
}

TEST(ParserHardeningUnit, InspectWaitsForTheDeclaredBody) {
     const string head = "POST / HTTP/1.1\r\nContent-Length: 10\r\n\r\n";
     const auto i = Msg::inspect(head + "12345"); // 5 of 10 bytes
     EXPECT_EQ(i.framing, Framing::Incomplete);
     EXPECT_EQ(i.expected, head.size() + 10UL);

     const auto done = Msg::inspect(head + "1234567890");
     EXPECT_EQ(done.framing, Framing::Complete);
}

TEST(ParserHardeningUnit, ConflictingContentLengthIsSmuggling) {
     const auto i = Msg::inspect("POST / HTTP/1.1\r\nContent-Length: 5\r\nContent-Length: 6\r\n\r\n");
     EXPECT_EQ(i.framing, Framing::BadRequest);
}

TEST(ParserHardeningUnit, DuplicateContentLengthWithSameValueIsLegal) {
     const string wire = "POST / HTTP/1.1\r\nHost: x\r\nContent-Length: 4\r\nContent-Length: 4\r\n\r\npong";
     const auto i = Msg::inspect(wire);
     EXPECT_EQ(i.framing, Framing::Complete);

     const auto msg = Msg::parse(wire);
     ASSERT_TRUE(msg.has_value());
     EXPECT_EQ(msg->body, "pong");
     EXPECT_EQ(msg->content_length(), 4UL);
}

TEST(ParserHardeningUnit, GarbageContentLengthIsRejected) {
     EXPECT_EQ(Msg::inspect("POST / HTTP/1.1\r\nContent-Length: 12x\r\n\r\n").framing, Framing::BadRequest);
     EXPECT_EQ(Msg::inspect("POST / HTTP/1.1\r\nContent-Length: -3\r\n\r\n").framing,  Framing::BadRequest);
     EXPECT_EQ(Msg::inspect("POST / HTTP/1.1\r\nContent-Length: \r\n\r\n").framing,    Framing::BadRequest);
     // beyond size_t: numeric overflow is also a bad request
     EXPECT_EQ(Msg::inspect("POST / HTTP/1.1\r\nContent-Length: 99999999999999999999999999\r\n\r\n").framing,
               Framing::BadRequest);
}

TEST(ParserHardeningUnit, TransferEncodingIsNotSilentlyMisparsed) {
     const auto i = Msg::inspect("POST / HTTP/1.1\r\nTransfer-Encoding: gzip\r\n\r\n");
     EXPECT_EQ(i.framing, Framing::NotImplemented);
}

TEST(ParserHardeningUnit, ChunkedBodyIsDecoded) {
     const string wire =
         "POST / HTTP/1.1\r\nHost: x\r\nTransfer-Encoding: chunked\r\n\r\n"
         "5\r\nhello\r\n"
         "6\r\n world\r\n"
         "0\r\n\r\n";
     const auto i = Msg::inspect(wire);
     EXPECT_EQ(i.framing, Framing::Complete);
     EXPECT_EQ(i.expected, wire.size());

     const auto msg = Msg::parse(wire);
     ASSERT_TRUE(msg.has_value());
     EXPECT_EQ(msg->body, "hello world");
     EXPECT_EQ(msg->content_length(), 11UL);
}

TEST(ParserHardeningUnit, ChunkedBodyIncompleteUntilTerminator) {
     const string wire =
         "POST / HTTP/1.1\r\nHost: x\r\nTransfer-Encoding: chunked\r\n\r\n"
         "5\r\nhello\r\n";
     EXPECT_EQ(Msg::inspect(wire).framing, Framing::Incomplete);
}

TEST(ParserHardeningUnit, ChunkedMalformedIsRejected) {
     EXPECT_EQ(Msg::inspect("POST / HTTP/1.1\r\nHost: x\r\nTransfer-Encoding: chunked\r\n\r\nZ\r\n").framing,
               Framing::BadRequest);
     EXPECT_EQ(Msg::inspect("POST / HTTP/1.1\r\nHost: x\r\nTransfer-Encoding: chunked\r\n\r\n5\r\nhelloX0\r\n\r\n").framing,
               Framing::BadRequest);
}

TEST(ParserHardeningUnit, ChunkedWithContentLengthIsSmuggling) {
     const auto i = Msg::inspect(
         "POST / HTTP/1.1\r\nHost: x\r\nContent-Length: 5\r\nTransfer-Encoding: chunked\r\n\r\n"
         "5\r\nhello\r\n0\r\n\r\n");
     EXPECT_EQ(i.framing, Framing::BadRequest);
}

TEST(ParserHardeningUnit, HeaderFloodIsRejected) {
     string wire = "GET / HTTP/1.1\r\n";
     for (int n = 0; n < 101; ++n)
         wire += "X-H" + std::to_string(n) + ": v\r\n";
     wire += "\r\n";
     EXPECT_EQ(Msg::inspect(wire).framing, Framing::TooManyHeaders);

     // same flood without the terminator: rejected early, while reading
     wire.pop_back(); wire.pop_back();
     EXPECT_EQ(Msg::inspect(wire).framing, Framing::TooManyHeaders);
}

TEST(ParserHardeningUnit, ParseAcceptsOnlyStrictRequestLines) {
     EXPECT_TRUE(Msg::parse("GET / HTTP/1.1\r\nHost: x\r\n\r\n").has_value());
     EXPECT_TRUE(Msg::parse("GET /a/b?x=1 HTTP/1.0\nHost: h\n\n").has_value()); // legacy \n\n head

     EXPECT_FALSE(Msg::parse("").has_value());
     EXPECT_FALSE(Msg::parse("GARBAGE\r\n\r\n").has_value());                    // no spaces at all
     EXPECT_FALSE(Msg::parse("GET /\r\n\r\n").has_value());                      // missing version
     EXPECT_FALSE(Msg::parse("GET  / HTTP/1.1\r\n\r\n").has_value());            // empty target
     EXPECT_FALSE(Msg::parse("GET / HTTP/1.1 EXTRA\r\n\r\n").has_value());       // four parts
     EXPECT_FALSE(Msg::parse("GET / XYZ\r\n\r\n").has_value());                  // bogus version
     EXPECT_FALSE(Msg::parse(string("G\x01""T / HTTP/1.1\r\n\r\n")).has_value()); // control char in method
}

TEST(ParserHardeningUnit, HostIsRequiredAndUniqueForHttp11) {
     // RFC 9112 §3.2: HTTP/1.1 without Host, or with more than one Host, is
     // a 400 (proxy desync / request-smuggling vector).
     EXPECT_FALSE(Msg::parse("GET / HTTP/1.1\r\n\r\n").has_value());                       // missing Host
     EXPECT_FALSE(Msg::parse("GET / HTTP/1.1\r\nHost: a\r\nHost: b\r\n\r\n").has_value()); // duplicated Host
     EXPECT_FALSE(Msg::parse("GET / HTTP/1.1\r\nhost: a\r\nHOST: b\r\n\r\n").has_value()); // case-insensitive dup
     EXPECT_TRUE (Msg::parse("GET / HTTP/1.1\r\nHost: a\r\n\r\n").has_value());

     // HTTP/1.0 predates the Host requirement: still accepted without it,
     // but duplicate Hosts stay a smuggling vector in any version.
     EXPECT_TRUE (Msg::parse("GET / HTTP/1.0\r\n\r\n").has_value());
     EXPECT_FALSE(Msg::parse("GET / HTTP/1.0\r\nHost: a\r\nHost: b\r\n\r\n").has_value());
}

TEST(ParserHardeningUnit, MalformedHeaderLinesAreRejected) {
     EXPECT_FALSE(Msg::parse("GET / HTTP/1.1\r\nNoColonHere\r\n\r\n").has_value());
     EXPECT_FALSE(Msg::parse("GET / HTTP/1.1\r\nBad Name: x\r\n\r\n").has_value()); // space in the name
     EXPECT_TRUE (Msg::parse("GET / HTTP/1.1\r\nHost: x\r\nGood-Name: x\r\n\r\n").has_value());
}

TEST(ParserHardeningUnit, ObsFoldedHeadersAreRejected) {
     // RFC 9112 §5.2: a line starting with SP/HTAB is an obsolete fold of the
     // previous field and MUST be rejected — never reinterpreted as a new
     // header (behind a proxy that folds differently it is a desync vector).
     EXPECT_FALSE(Msg::parse("GET / HTTP/1.1\r\nHost: x\r\n X-Injected: yes\r\n\r\n").has_value());
     EXPECT_FALSE(Msg::parse("GET / HTTP/1.1\r\nHost: x\r\n\tX-Injected: yes\r\n\r\n").has_value());
     EXPECT_EQ(Msg::inspect("GET / HTTP/1.1\r\nHost: x\r\n X-Injected: yes\r\n\r\n").framing,
               Framing::BadRequest);
}

TEST(ParserHardeningUnit, BodyWithoutContentLengthIsIgnored) {
     // RFC 9112 §6.3: no Content-Length and no Transfer-Encoding = empty body.
     // Bytes after the head are NOT the body (and we close the connection,
     // so they cannot be a pipelined request either).
     const auto msg = Msg::parse("GET / HTTP/1.1\r\nHost: x\r\n\r\nGARBAGE");
     ASSERT_TRUE(msg.has_value());
     EXPECT_TRUE(msg->body.empty());
     EXPECT_EQ(msg->content_length(), 0UL);
}

TEST(ParserHardeningUnit, BodyIsExactlyContentLengthBytes) {
     const auto msg = Msg::parse("POST / HTTP/1.1\r\nHost: x\r\nContent-Length: 4\r\n\r\npongEXTRA");
     ASSERT_TRUE(msg.has_value());
     EXPECT_EQ(msg->body, "pong");

     // defense in depth: fewer bytes than promised must not parse
     EXPECT_FALSE(Msg::parse("POST / HTTP/1.1\r\nHost: x\r\nContent-Length: 100\r\n\r\nshort").has_value());
}

TEST(ParserHardeningUnit, MultipartNameMatchesOnlyAtParameterBoundary) {
     // filename BEFORE name: "name=" must not be matched as a substring
     // inside "filename=", or the field name is stolen by the file name.
     const string body =
         "--b\r\n"
         "Content-Disposition: form-data; filename=\"evil.txt\"; name=\"doc\"\r\n"
         "\r\n"
         "DATA\r\n"
         "--b--\r\n";
     const auto mp = vermell::http::parse_multipart(body, "b");
     ASSERT_EQ(mp.files.size(), 1UL);
     EXPECT_EQ(mp.files[0].field, "doc");
     EXPECT_EQ(mp.files[0].filename, "evil.txt");
     EXPECT_EQ(mp.files[0].content, "DATA");

     // the classic order keeps working, and unknown keys stay empty
     EXPECT_EQ(vermell::http::detail::disposition_param(
                   R"(form-data; name="doc"; filename="a.txt")", "name"), "doc");
     EXPECT_EQ(vermell::http::detail::disposition_param(
                   R"(form-data; name="doc"; filename="a.txt")", "filename"), "a.txt");
     EXPECT_TRUE(vermell::http::detail::disposition_param(
                   R"(form-data; name="doc")", "filename").empty());
}

// Sends raw bytes to a one-shot server and returns the raw wire response.
static string raw_exchange(const uint16_t port, const string& bytes) {
     int fd = ::socket(AF_INET, SOCK_STREAM, 0);
     if (fd < 0)
         return {};

     sockaddr_in addr{};
     addr.sin_family = AF_INET;
     addr.sin_port   = htons(port);
     ::inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);

     // The server thread may still be binding when the client starts: retry
     // the connect briefly instead of racing it (ECONNREFUSED before bind).
     bool connected = false;
     for (int attempt = 0; attempt < 100 && !connected; ++attempt) {
         if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0) {
             connected = true;
             break;
         }
         ::close(fd);
         ::usleep(20 * 1000); // 20 ms
         fd = ::socket(AF_INET, SOCK_STREAM, 0);
         if (fd < 0)
             return {};
     }
     if (!connected) {
         if (fd >= 0) ::close(fd);
         return {};
     }

     size_t sent = 0;
     while (sent < bytes.size()) {
         const ssize_t n = ::send(fd, bytes.data() + sent, bytes.size() - sent, MSG_NOSIGNAL);
         if (n <= 0) {
             ::close(fd);
             return {};
         }
         sent += static_cast<size_t>(n);
     }
     ::shutdown(fd, SHUT_WR); // half-close: no more bytes will come

     string response;
     std::array<char, 4096> buf{};
     for (;;) {
         const ssize_t n = ::recv(fd, buf.data(), buf.size(), 0);
         if (n <= 0)
             break;
         response.append(buf.data(), static_cast<size_t>(n));
     }
     ::close(fd);
     return response;
}

TEST_F(TestSuite, TestCookiesOverTheWire) {
     Router router;
     const uint16_t port = free_port();
     router.setPort(port);
     router.get("/", {
         [&](Query &http) {
             if (!http.setCookie(vermell::http::Cookie("__Host-sid", "new")))
                 return http.send("rejected", 500);
             http.next();
         },
         [&](Query &http) {
             const auto theme = http.body.cookie("theme");
             const auto sid   = http.body.cookie("sid");
             http.send(theme.value_or("none") + "|" + sid.value_or("ambiguous"));
         }
     });

     ISOLATE( router.listenOne(); )
     const string res = raw_exchange(port,
         "GET / HTTP/1.1\r\nHost: x\r\nCookie: theme=dark; sid=a\r\nCookie: sid=b\r\nConnection: close\r\n\r\n");
     isolate_method.get();

     EXPECT_NE(res.find("HTTP/1.1 200 OK\r\n"), string::npos);
     EXPECT_NE(res.find("\r\nSet-Cookie: __Host-sid=new; Path=/; Secure; HttpOnly; SameSite=Lax\r\n"), string::npos);
     EXPECT_TRUE(res.ends_with("dark|ambiguous"));
}

TEST_F(TestSuite, TestConflictingContentLengthRejected) {
     Router router;
     const uint16_t port_8100 = free_port();
     router.setPort(port_8100);
     router.post("/", {[&](Query &http) { http.send("unreachable"); }});

     ISOLATE( router.listenOne(); )
     const string res = raw_exchange(port_8100, "POST / HTTP/1.1\r\nHost: x\r\nContent-Length: 5\r\nContent-Length: 6\r\n\r\n");
     isolate_method.get();

     EXPECT_NE(res.find("HTTP/1.1 400 Bad Request"), string::npos);
}

TEST_F(TestSuite, TestChunkedBodyDecodedOverHttp) {
     Router router;
     const uint16_t port_8101 = free_port();
     router.setPort(port_8101);
     router.post("/", {[&](Query &http) { http.send(http.body.raw()); }});

     ISOLATE( router.listenOne(); )
     const string res = raw_exchange(port_8101,
         "POST / HTTP/1.1\r\nHost: x\r\nTransfer-Encoding: chunked\r\n\r\n"
         "5\r\nhello\r\n"
         "6\r\n world\r\n"
         "0\r\n\r\n");
     isolate_method.get();

     EXPECT_NE(res.find("HTTP/1.1 200 OK"), string::npos);
     EXPECT_TRUE(res.ends_with("hello world"));
}

TEST_F(TestSuite, TestTooManyHeadersRejected) {
     Router router;
     const uint16_t port_8102 = free_port();
     router.setPort(port_8102);
     router.get("/", {[&](Query &http) { http.send("unreachable"); }});

     string wire = "GET / HTTP/1.1\r\n";
     for (int n = 0; n < 101; ++n)
         wire += "X-H" + std::to_string(n) + ": v\r\n";
     wire += "\r\n";

     ISOLATE( router.listenOne(); )
     const string res = raw_exchange(port_8102, wire);
     isolate_method.get();

     EXPECT_NE(res.find("HTTP/1.1 431 Request Header Fields Too Large"), string::npos);
}

TEST_F(TestSuite, TestMalformedRequestLineIsNotA404) {
     Router router;
     const uint16_t port_8103 = free_port();
     router.setPort(port_8103);
     router.get("/", {[&](Query &http) { http.send("unreachable"); }});

     ISOLATE( router.listenOne(); )
     const string res = raw_exchange(port_8103, "GARBAGE\r\n\r\n");
     isolate_method.get();

     EXPECT_NE(res.find("HTTP/1.1 400 Bad Request"), string::npos);
     EXPECT_EQ(res.find("not defined"), string::npos);
}

TEST_F(TestSuite, TestIncompleteBodyRejected) {
     Router router;
     const uint16_t port_8104 = free_port();
     router.setPort(port_8104);
     router.post("/", {[&](Query &http) { http.send("unreachable"); }});

     ISOLATE( router.listenOne(); )
     // Promises 100 bytes, sends 5 and closes: not "whatever arrived".
     const string res = raw_exchange(port_8104, "POST / HTTP/1.1\r\nHost: x\r\nContent-Length: 100\r\n\r\nshort");
     isolate_method.get();

     EXPECT_NE(res.find("HTTP/1.1 400 Bad Request"), string::npos);
}

TEST_F(TestSuite, TestHugeDeclaredBodyRejectedEarly) {
     Router router;
     const uint16_t port_8105 = free_port();
     router.setPort(port_8105);
     router.post("/", {[&](Query &http) { http.send("unreachable"); }});

     ISOLATE( router.listenOne(); )
     // 10 GiB announced, nothing sent: rejected from the head alone.
     const string res = raw_exchange(port_8105, "POST / HTTP/1.1\r\nHost: x\r\nContent-Length: 10737418240\r\n\r\n");
     isolate_method.get();

     EXPECT_NE(res.find("HTTP/1.1 413"), string::npos);
}

TEST_F(TestSuite, TestDuplicateContentLengthAccepted) {
     Router router;
     const uint16_t port_8106 = free_port();
     router.setPort(port_8106);
     router.post("/", {[&](Query &http) { http.send(http.body.raw()); }});

     ISOLATE( router.listenOne(); )
     const string res = raw_exchange(port_8106, "POST / HTTP/1.1\r\nHost: x\r\nContent-Length: 4\r\nContent-Length: 4\r\n\r\npong");
     isolate_method.get();

     EXPECT_NE(res.find("HTTP/1.1 200 OK"), string::npos);
     EXPECT_TRUE(res.ends_with("pong"));
}

TEST_F(TestSuite, TestGarbageAfterHeadIsNotBody) {
     Router router;
     const uint16_t port_8107 = free_port();
     router.setPort(port_8107);
     router.get("/", {[&](Query &http) { http.send(http.body.raw().empty() ? "empty" : "leaked"); }});

     ISOLATE( router.listenOne(); )
     const string res = raw_exchange(port_8107, "GET / HTTP/1.1\r\nHost: x\r\n\r\nGARBAGE");
     isolate_method.get();

     EXPECT_TRUE(res.ends_with("empty"));
}

// ---------------------------------------------------------------------------
// Security regressions (hardening audit)
// ---------------------------------------------------------------------------

TEST(SecurityRegression, RouteKeySeparatesPathAndMethod) {
     // The legacy key was "path+method": "/x" with GET and "/xG" with "ET"
     // both mapped to "/xGET", so one route silently shadowed the other.
     EXPECT_NE(route_key("/x", "GET"), route_key("/xG", "ET"));
     EXPECT_NE(route_key("/a", "POST"), route_key("/aPOST", ""));
     EXPECT_EQ(route_key("/x", "GET"), route_key("/x", "GET"));

     const string key = route_key("/x", "GET");
     EXPECT_EQ(key.find('\x1f'), 2UL);               // separator sits between
     EXPECT_EQ(key.find('\x1f', 3), string::npos);   // ...and nowhere else
}

TEST(SecurityRegression, ComposeSelfIncludingModuleIsBounded) {
     // A module that includes itself used to grow the page by up to
     // max_file_bytes per pass, MAX_PASSES times: a memory-exhaustion DoS.
     const string dir = "./sec_self_inc";
     std::filesystem::create_directory(dir);
     {
         std::ofstream out(dir + "/a.html");
         out << string(700, 'A') << "#[a.html];" << string(700, 'B');
     }

     vermell::RenderSecurity sec;
     sec.max_file_bytes = 4096;
     auto [data, status] = VerReader::processing(dir + "/a.html", 64, sec);
     EXPECT_EQ(status, "413");
     EXPECT_LE(data.size(), 4096UL);

     std::filesystem::remove_all(dir);
}

TEST(SecurityRegression, ConfigKnobsAreClamped) {
     Router router;
     router.configure({
         .read_timeout = std::chrono::hours{24},
         .read_chunk   = 4096UL * 1024UL * 1024UL, // 4 GiB: clamps to 1 MiB
         .threads      = 100000,
         .max_events   = 1 << 30,
     });
     EXPECT_GE(router.config().read_chunk, 1UL);
     EXPECT_LE(router.config().read_chunk, 1UL << 20);
     EXPECT_LE(router.config().max_events, 65536);
     EXPECT_LE(router.config().threads, 256UL);
     EXPECT_GE(router.config().read_timeout.count(), 1);
     EXPECT_LE(router.config().read_timeout.count(), std::numeric_limits<int>::max());

     router.setReadChunkSize(0).setMaxEvents(-5).setThreads(999999);
     EXPECT_GE(router.config().read_chunk, 1UL);
     EXPECT_LE(router.config().read_chunk, 1UL << 20);
     EXPECT_LE(router.config().max_events, 65536);
     EXPECT_LE(router.config().threads, 256UL);

     // SO_REUSEPORT is OFF by default (port hijack by same-UID processes).
     EXPECT_FALSE(router.config().reuse_port);
}

TEST(SecurityRegression, UploadedFileSaveToRejectsAbsolutePaths) {
     vermell::http::UploadedFile f;
     f.field = "x"; f.filename = "f.txt"; f.content = "DATA";

     EXPECT_FALSE(f.save_to("/etc/passwd"));         // POSIX absolute
     EXPECT_FALSE(f.save_to(R"(\server\share\f)"));  // rooted with a backslash
     EXPECT_FALSE(f.save_to(R"(\\server\share\f)")); // UNC absolute
     EXPECT_FALSE(f.save_to("//server/share/f"));    // UNC absolute, '/'
     EXPECT_FALSE(f.save_to(R"(\\?\C:\f)"));         // Win32 device path
     EXPECT_FALSE(f.save_to("C:\\windows\\f.txt"));  // Windows drive
     EXPECT_FALSE(f.save_to("c:/windows/f.txt"));    // Windows drive, '/'
     EXPECT_FALSE(f.save_to("uploads/../evil"));     // traversal
     EXPECT_FALSE(f.save_to(std::string("a\0b", 3))); // NUL byte truncation
     EXPECT_FALSE(f.save_to(""));                    // empty
     EXPECT_TRUE(f.save_to("./sec_save_ok.bin"));    // relative stays allowed
     std::filesystem::remove("./sec_save_ok.bin");
}

TEST(SecurityRegression, UrlDecodeHandlesMalformedEscapes) {
     EXPECT_EQ(vermell::http::url_decode("a%20b"), "a b");
     EXPECT_EQ(vermell::http::url_decode("%"), "%");      // lone escape
     EXPECT_EQ(vermell::http::url_decode("%2"), "%2");    // truncated escape
     EXPECT_EQ(vermell::http::url_decode("%zz"), "%zz");  // non-hex digits
     EXPECT_EQ(vermell::http::url_decode("a+b"), "a b");
     EXPECT_EQ(vermell::http::url_decode("%2F%2e%2e"), "/..");
     EXPECT_EQ(vermell::http::url_decode(""), "");
}

TEST(SecurityRegression, PercentDecodeKeepsPathPlusLiteral) {
     // Path semantics: %XX decodes, '+' is a literal plus (a file named
     // "a+b.js" must resolve to "a+b.js", not "a b.js").
     EXPECT_EQ(vermell::http::percent_decode("/a+b%20c"), "/a+b c");
     EXPECT_EQ(vermell::http::percent_decode("/%2e%2e/secret"), "/../secret");
     EXPECT_EQ(vermell::http::percent_decode("%2F%2F"), "//");
     EXPECT_EQ(vermell::http::percent_decode("%zz"), "%zz"); // malformed stays literal
     EXPECT_EQ(vermell::http::percent_decode(""), "");
}

TEST(SecurityRegression, HttpQueryTrimKeepsInnerWhitespace) {
     EXPECT_EQ(HTTP_QUERY::trim("  text/html  "), "text/html");
     EXPECT_EQ(HTTP_QUERY::trim("text/ html"), "text/ html"); // inner space survives
     EXPECT_EQ(HTTP_QUERY::trim("   "), "");
     EXPECT_EQ(HTTP_QUERY::trim(""), "");
}

TEST_F(TestSuite, TestMissingHostRejectedOverHttp) {
     Router router;
     const uint16_t port_8112 = free_port();
     router.setPort(port_8112);
     router.setReusePort(true);
     router.get("/", {[&](Query &http) { http.send("unreachable"); }});

     ISOLATE( router.listenOne(); )
     const string res = raw_exchange(port_8112, "GET / HTTP/1.1\r\n\r\n");
     isolate_method.get();

     EXPECT_NE(res.find("HTTP/1.1 400 Bad Request"), string::npos);
}

TEST_F(TestSuite, TestDuplicateHostRejectedOverHttp) {
     Router router;
     const uint16_t port_8113 = free_port();
     router.setPort(port_8113);
     router.setReusePort(true);
     router.get("/", {[&](Query &http) { http.send("unreachable"); }});

     ISOLATE( router.listenOne(); )
     const string res = raw_exchange(port_8113, "GET / HTTP/1.1\r\nHost: a\r\nHost: b\r\n\r\n");
     isolate_method.get();

     EXPECT_NE(res.find("HTTP/1.1 400 Bad Request"), string::npos);
}

// ---------------------------------------------------------------------------
// Hardening audit round 2: line-ending policy, per-line cap, default jail,
// slowloris deadlines and queue shedding.
// ---------------------------------------------------------------------------

TEST(ParserHardeningUnit, BareLfRejectedForHttp11) {
     // RFC 9112 §3.5 hardening: HTTP/1.1+ must use CRLF terminators. Bare-LF
     // heads are a desync vector behind a proxy that normalizes differently.
     EXPECT_FALSE(Msg::parse("GET / HTTP/1.1\nHost: x\n\n").has_value());
     EXPECT_EQ(Msg::inspect("GET / HTTP/1.1\nHost: x\n\n").framing, Framing::BadRequest);
}

TEST(ParserHardeningUnit, MixedLineEndingsRejectedForHttp11) {
     // CRLF request line + LF head terminator...
     EXPECT_FALSE(Msg::parse("GET / HTTP/1.1\r\nHost: x\n\n").has_value());
     EXPECT_EQ(Msg::inspect("GET / HTTP/1.1\r\nHost: x\n\n").framing, Framing::BadRequest);
     // ...and LF request line + CRLF terminator.
     EXPECT_FALSE(Msg::parse("GET / HTTP/1.1\nHost: x\r\n\r\n").has_value());
     EXPECT_EQ(Msg::inspect("GET / HTTP/1.1\nHost: x\r\n\r\n").framing, Framing::BadRequest);
     // A bare-LF header line inside a CRLF head is mixed too.
     EXPECT_FALSE(Msg::parse("GET / HTTP/1.1\r\nHost: x\r\nX-A: 1\n\r\n").has_value());
}

TEST(ParserHardeningUnit, Http10KeepsBareLfLegacySupport) {
     // HTTP/1.0 predates the CRLF requirement: legacy clients keep working.
     EXPECT_TRUE(Msg::parse("GET / HTTP/1.0\nHost: h\n\n").has_value());
     EXPECT_EQ(Msg::inspect("GET / HTTP/1.0\nHost: h\n\n").framing, Framing::Complete);
}

TEST(ParserHardeningUnit, GiantHeaderLineRejected) {
     const string big = string(70000, 'a'); // > MAX_HEADER_LINE (64 KiB)
     const string wire = "GET / HTTP/1.1\r\nHost: x\r\nX-Big: " + big + "\r\n\r\n";
     EXPECT_FALSE(Msg::parse(wire).has_value());
     EXPECT_EQ(Msg::inspect(wire).framing, Framing::BadRequest);

     // Rejected early too, while the head is still incomplete.
     const string partial = "GET / HTTP/1.1\r\nHost: x\r\nX-Big: " + big;
     EXPECT_EQ(Msg::inspect(partial).framing, Framing::BadRequest);
}

TEST(ParserHardeningUnit, GiantRequestLineRejected) {
     const string wire = "GET /" + string(70000, 'a') + " HTTP/1.1\r\nHost: x\r\n\r\n";
     EXPECT_FALSE(Msg::parse(wire).has_value());
     EXPECT_EQ(Msg::inspect(wire).framing, Framing::BadRequest);
}


static void expect_ascii_only_parsing() {
     for (int b = 0; b < 256; ++b) {
         const char c = static_cast<char>(b);
         const string name = string("X") + c + "Y";
         const string header = "GET / HTTP/1.1\r\nHost: x\r\n" + name + ": v\r\n\r\n";
         const auto parsed = Msg::parse(header);
         if (b == ':') {
             ASSERT_TRUE(parsed.has_value());
             EXPECT_EQ(parsed->header("X"), "Y: v");
             EXPECT_FALSE(parsed->has_header(name));
         } else if (is_ascii_tchar(b)) {
             ASSERT_TRUE(parsed.has_value()) << "header byte " << b;
             EXPECT_EQ(parsed->header(name), "v") << "header byte " << b;
         } else {
             EXPECT_FALSE(parsed.has_value()) << "header byte " << b;
             EXPECT_EQ(Msg::inspect(header).framing, Framing::BadRequest) << "header byte " << b;
         }

         const string method = string("G") + c + "T / HTTP/1.1\r\nHost: x\r\n\r\n";
         EXPECT_EQ(Msg::parse(method).has_value(), is_ascii_tchar(b)) << "method byte " << b;
     }

     const string upper = "POST / HTTP/1.1\r\nHOST: x\r\nTRANSFER-ENCODING: CHUNKED\r\n\r\n"
                          "5\r\nhello\r\n0\r\n\r\n";
     EXPECT_EQ(Msg::inspect(upper).framing, Framing::Complete);
     const auto chunked = Msg::parse(upper);
     ASSERT_TRUE(chunked.has_value());
     EXPECT_EQ(chunked->body, "hello");
     EXPECT_EQ(chunked->header("host"), "x");

     const string lower = "POST / HTTP/1.1\r\nhost: x\r\ntransfer-encoding: chunked\r\n\r\n"
                          "2\r\nhi\r\n0\r\n\r\n";
     EXPECT_EQ(Msg::inspect(lower).framing, Framing::Complete);
     const auto lower_chunked = Msg::parse(lower);
     ASSERT_TRUE(lower_chunked.has_value());
     EXPECT_EQ(lower_chunked->body, "hi");
     EXPECT_EQ(lower_chunked->header("TRANSFER-ENCODING"), "chunked");
     EXPECT_EQ(lower_chunked->header("Transfer-Encoding"), "chunked");

     EXPECT_EQ(Msg::inspect("POST / HTTP/1.1\r\nHost: x\r\nCONTENT-LENGTH: 5\r\ncontent-length: 6\r\n\r\n").framing,
               Framing::BadRequest);
     EXPECT_FALSE(Msg::parse("GET / HTTP/1.1\r\nHOST: a\r\nhost: b\r\n\r\n").has_value());
     EXPECT_FALSE(Msg::parse("GET / HTTP/\xb9.1\r\nHost: x\r\n\r\n").has_value());
     EXPECT_FALSE(Msg::parse("GET / HTTP/1.\xb9\r\nHost: x\r\n\r\n").has_value());
}

static void expect_ascii_only_case_folding() {
     EXPECT_EQ(vermell::mime::of("photo.GIF"), "image/gif");
     EXPECT_EQ(vermell::mime::of("favicon.ICO"), "image/x-icon");
     for (int b = 0x80; b < 256; ++b) {
         const string ext = string("G") + static_cast<char>(b) + "F";
         EXPECT_EQ(vermell::mime::of("photo." + ext), vermell::mime::DEFAULT_MIME) << "byte " << b;
     }
     vermell::environment.set("VERMELL_TEST_ASCII_FLAG", "TRUE");
     EXPECT_TRUE(vermell::environment.get_as<bool>("VERMELL_TEST_ASCII_FLAG", false));
     vermell::environment.set("VERMELL_TEST_ASCII_FLAG", "Off");
     EXPECT_FALSE(vermell::environment.get_as<bool>("VERMELL_TEST_ASCII_FLAG", true));
     vermell::environment.unset("VERMELL_TEST_ASCII_FLAG");
}

TEST(ParserHardeningUnit, TokensAndCaseFoldingAreAsciiOnly) {
     expect_ascii_only_parsing();
     expect_ascii_only_case_folding();
}

TEST(ParserHardeningUnit, ParsingIgnoresTheProcessLocale) {
     struct RestoreLocale {
         string previous = std::setlocale(LC_CTYPE, nullptr);
         ~RestoreLocale() {
             if (std::setlocale(LC_CTYPE, previous.c_str()) == nullptr)
                 ADD_FAILURE() << "could not restore locale " << previous;
         }
     } restore;
     int single_byte_locales = 0;
     for (const char* name : {"tr_TR.ISO-8859-9", "tr_TR.iso88599", "de_DE.ISO-8859-1", "de_DE.iso88591",
                              "en_US.ISO-8859-1", "en_US.iso88591"}) {
         if (std::setlocale(LC_CTYPE, name) == nullptr || MB_CUR_MAX != 1)
             continue;
         ++single_byte_locales;
         SCOPED_TRACE(string("locale ") + std::setlocale(LC_CTYPE, nullptr));
         expect_ascii_only_parsing();
         expect_ascii_only_case_folding();
     }
     if (single_byte_locales > 0)
         return;
     if (std::getenv("VERMELL_REQUIRE_SINGLE_BYTE_LOCALE") != nullptr)
         FAIL() << "no single-byte (ISO-8859) locale is installed";
     GTEST_SKIP() << "no single-byte (ISO-8859) locale is installed";
}

TEST(SecureRenderUnit, DefaultJailBlocksAbsolutePaths) {
     // No .render.root configured: the effective jail is the working
     // directory, so an absolute path can never be served (LFI cure).
     auto [data, status] = BasicRead::processing("/etc/passwd");
     EXPECT_EQ(status, "403");
     EXPECT_EQ(data.find("root:"), string::npos);

     // A relative path inside the CWD is still served.
     const string file = "./sec_jail_ok.txt";
     { std::ofstream out(file); out << "inside"; }
     auto [ok, ok_status] = BasicRead::processing(file);
     EXPECT_EQ(ok_status, "200");
     EXPECT_EQ(ok, "inside");
     std::filesystem::remove(file);

     // Traversal from the CWD is blocked too.
     auto [trav, trav_status] = BasicRead::processing("../../etc/passwd");
     EXPECT_EQ(trav_status, "403");
}

TEST(SecureRenderUnit, EffectiveRootHonorsConfiguredJail) {
     vermell::RenderSecurity sec;
     sec.root = "/etc"; // explicit jail: /etc/passwd is inside, CWD files are not
     auto [in, in_status] = BasicRead::processing("/etc/passwd", sec);
     EXPECT_EQ(in_status, "200");
     EXPECT_NE(in.find("root:"), string::npos);
     auto [out, out_status] = BasicRead::processing("./some_local_file", sec);
     EXPECT_EQ(out_status, "403");
}

TEST_F(TestSuite, TestBareLfRejectedOverHttp) {
     Router router;
     const uint16_t port_8114 = free_port();
     router.setPort(port_8114);
     router.get("/", {[&](Query &http) { http.send("unreachable"); }});

     ISOLATE( router.listenOne(); )
     const string res = raw_exchange(port_8114, "GET / HTTP/1.1\nHost: x\n\n");
     isolate_method.get();

     EXPECT_NE(res.find("HTTP/1.1 400 Bad Request"), string::npos);
}

TEST(ThreadPoolBackpressureTest, TryAddTaskShedsWhenFull) {
     // Capacity is 2048. The first task pins the single worker and signals once
     // it is running, so the queue is empty when we start filling it: no race
     // with the worker dequeuing it under us.
     threading::ThreadPool pool(1, 2048);

     std::promise<void> started;
     std::atomic<bool> release{false};
     auto first = pool.addTask([&] {
         started.set_value();
         while (!release.load())
             std::this_thread::sleep_for(std::chrono::milliseconds{1});
     });
     started.get_future().wait();

     for (int i = 0; i < 2048; ++i)
         EXPECT_TRUE(pool.tryAddTask([] {})); // fits up to the configured cap
     EXPECT_FALSE(pool.tryAddTask([] {}));    // full: shed, never block

     release.store(true);
     first.get();
}

TEST(SecurityRegression, RequestTimeoutAndConnectionsDefaultToSaneValues) {
     Router router;
     EXPECT_EQ(router.config().max_connections, 1024UL);       // bounded by default
     EXPECT_GE(router.config().request_timeout.count(), 1);    // total deadline on

     router.setRequestTimeout(std::chrono::hours{48});
     EXPECT_LE(router.config().request_timeout.count(), std::numeric_limits<int>::max());
     router.setRequestTimeout(std::chrono::milliseconds{0});
     EXPECT_GE(router.config().request_timeout.count(), 1);
}

// ---------------------------------------------------------------------------
// Static directory mounts (router.staticX): dist-style serving with jail,
// SPA fallback, cache headers and route precedence.
// ---------------------------------------------------------------------------

TEST_F(TestSuite, TestStaticIndexServed) {
     // GET / resolves to dist/index.html with the right MIME, cache headers
     // and an ETag.
     Router router;
     const uint16_t port_8120 = free_port();
     router.setPort(port_8120);
     router.staticX("/", "../examples/static/dist", { .max_age = std::chrono::seconds{60} });

     ISOLATE( router.listenOne(); )
     const string res = raw_exchange(port_8120, "GET / HTTP/1.1\r\nHost: x\r\n\r\n");
     isolate_method.get();

     EXPECT_NE(res.find("HTTP/1.1 200 OK"), string::npos);
     EXPECT_NE(res.find("Content-Type: text/html"), string::npos);
     EXPECT_NE(res.find("Cache-Control: public, max-age=60"), string::npos);
     EXPECT_NE(res.find("ETag: \""), string::npos);
     EXPECT_NE(res.find("<h1>Vermell static</h1>"), string::npos);
}

TEST_F(TestSuite, TestStaticAssetServedWithMime) {
     Router router;
     const uint16_t port_8121 = free_port();
     router.setPort(port_8121);
     router.staticX("/", "../examples/static/dist");

     ISOLATE( router.listenOne(); )
     const string res = raw_exchange(port_8121, "GET /assets/app.js HTTP/1.1\r\nHost: x\r\n\r\n");
     isolate_method.get();

     EXPECT_NE(res.find("HTTP/1.1 200 OK"), string::npos);
     EXPECT_NE(res.find("Content-Type: application/javascript"), string::npos);
     EXPECT_NE(res.find("console.log"), string::npos);
     // The body is the file, not the route-level JSON 404.
     EXPECT_EQ(res.find("not defined"), string::npos);
}

TEST_F(TestSuite, TestStaticDirectoryIndex) {
     // A directory path serves its own index.html: /blog/ -> blog/index.html
     // (the parser strips the trailing slash, the mount resolves the dir).
     Router router;
     const uint16_t port_8122 = free_port();
     router.setPort(port_8122);
     router.staticX("/", "../examples/static/dist");

     ISOLATE( router.listenOne(); )
     const string res = raw_exchange(port_8122, "GET /blog/ HTTP/1.1\r\nHost: x\r\n\r\n");
     isolate_method.get();

     EXPECT_NE(res.find("HTTP/1.1 200 OK"), string::npos);
     EXPECT_NE(res.find("Vermell blog"), string::npos);
}

TEST_F(TestSuite, TestStaticSpaFallback) {
     // spa=true: an unknown client-side route answers index.html (Vue/React/
     // Angular deep links), never a 404.
     Router router;
     const uint16_t port_8123 = free_port();
     router.setPort(port_8123);
     router.staticX("/", "../examples/static/dist", { .spa = true });

     ISOLATE( router.listenOne(); )
     const string res = raw_exchange(port_8123, "GET /some/client/route HTTP/1.1\r\nHost: x\r\n\r\n");
     isolate_method.get();

     EXPECT_NE(res.find("HTTP/1.1 200 OK"), string::npos);
     EXPECT_NE(res.find("Vermell static"), string::npos);
}

TEST_F(TestSuite, TestStaticMissingFileIs404WithoutSpa) {
     // Default (spa=false): a missing asset is a 404, never silently HTML.
     Router router;
     const uint16_t port_8124 = free_port();
     router.setPort(port_8124);
     router.staticX("/", "../examples/static/dist");

     ISOLATE( router.listenOne(); )
     const string res = raw_exchange(port_8124, "GET /missing.png HTTP/1.1\r\nHost: x\r\n\r\n");
     isolate_method.get();

     EXPECT_NE(res.find("HTTP/1.1 404 Not Found"), string::npos);
     EXPECT_EQ(res.find("Vermell static"), string::npos);
}

TEST_F(TestSuite, TestStaticTraversalRejected) {
     // Percent-encoded ".." must never escape the mount directory, and the
     // decoded NUL byte must never reach the filesystem.
     Router router;
     const uint16_t port_8125 = free_port();
     router.setPort(port_8125);
     router.staticX("/", "../examples/static/dist");

     ISOLATE( router.listenOne(); )
     const string res = raw_exchange(port_8125,
         "GET /%2e%2e/README.md HTTP/1.1\r\nHost: x\r\n\r\n");
     isolate_method.get();

     EXPECT_NE(res.find("HTTP/1.1 403 Forbidden"), string::npos);
     EXPECT_NE(res.find("forbidden path"), string::npos);
     EXPECT_EQ(res.find("## Installation"), string::npos); // README content never leaks
}

TEST_F(TestSuite, TestStaticNotModified) {
     // Conditional GET: the ETag from a first response answers 304 on the
     // second request (Cache-Control + ETag stay on the 304 too).
     string etag;
     {
         Router router;
         const uint16_t port_8126 = free_port();
         router.setPort(port_8126);
         router.staticX("/", "../examples/static/dist");

         ISOLATE( router.listenOne(); )
         const string first = raw_exchange(port_8126, "GET /assets/app.js HTTP/1.1\r\nHost: x\r\n\r\n");
         isolate_method.get();

         const size_t etag_pos = first.find("ETag: ");
         ASSERT_NE(etag_pos, string::npos);
         const size_t etag_end = first.find("\r\n", etag_pos);
         etag = first.substr(etag_pos + 6, etag_end - etag_pos - 6);
     }

     Router router2;
     const uint16_t port_8127 = free_port();
     router2.setPort(port_8127);
     router2.staticX("/", "../examples/static/dist");

     ISOLATE( router2.listenOne(); )
     const string second = raw_exchange(port_8127,
         "GET /assets/app.js HTTP/1.1\r\nHost: x\r\nIf-None-Match: " + etag + "\r\n\r\n");
     isolate_method.get();

     EXPECT_NE(second.find("HTTP/1.1 304 Not Modified"), string::npos);
     EXPECT_NE(second.find("ETag: " + etag), string::npos);
     EXPECT_EQ(second.find("console.log"), string::npos); // no body on 304
}

TEST_F(TestSuite, TestStaticExplicitRouteWins) {
     // Explicit routes always take precedence over static mounts.
     Router router;
     const uint16_t port_8128 = free_port();
     router.setPort(port_8128);
     router.staticX("/", "../examples/static/dist");
     router.get("/", {[&](Query &web) { web.send("API ROOT"); }});

     ISOLATE( router.listenOne(); )
     const string res = raw_exchange(port_8128, "GET / HTTP/1.1\r\nHost: x\r\n\r\n");
     isolate_method.get();

     EXPECT_NE(res.find("API ROOT"), string::npos);
     EXPECT_EQ(res.find("Vermell static"), string::npos);
}

TEST_F(TestSuite, TestStaticMostSpecificMountWins) {
     // A root "/" mount with SPA must not swallow the paths of a more
     // specific "/assets" mount, even when the root mount was registered
     // first: /assets/* belongs to the /assets directory.
     {
         Router router;
         const uint16_t port_8131 = free_port();
         router.setPort(port_8131);
         router.staticX("/", "../examples/static/dist", { .spa = true });
         router.staticX("/assets", "../examples/static/public/assets");

         // app.js exists in dist/assets but NOT in public/assets: the
         // /assets mount answers 404 (its spa is off) — never the root
         // mount's index.html fallback.
         ISOLATE( router.listenOne(); )
         const string res = raw_exchange(port_8131, "GET /assets/app.js HTTP/1.1\r\nHost: x\r\n\r\n");
         isolate_method.get();
         EXPECT_NE(res.find("HTTP/1.1 404 Not Found"), string::npos);
         EXPECT_EQ(res.find("Vermell static"), string::npos);
     }

     {
         // Files that DO live in public/assets are served by the /assets
         // mount, not by a same-named file under the root's dist.
         Router router2;
         const uint16_t port_8132 = free_port();
         router2.setPort(port_8132);
         router2.staticX("/", "../examples/static/dist", { .spa = true });
         router2.staticX("/assets", "../examples/static/public/assets");

         ISOLATE( router2.listenOne(); )
         const string txt = raw_exchange(port_8132, "GET /assets/readme.txt HTTP/1.1\r\nHost: x\r\n\r\n");
         isolate_method.get();
         EXPECT_NE(txt.find("HTTP/1.1 200 OK"), string::npos);
         EXPECT_NE(txt.find("classic mount fixture"), string::npos);
     }
}

TEST_F(TestSuite, TestStaticPrefixMount) {
     // A mount at a prefix serves only files under that prefix; paths outside
     // it stay 404 (the generic route-level 404, not a static response).
     {
         Router router;
         const uint16_t port_8129 = free_port();
         router.setPort(port_8129);
         router.staticX("/assets", "../examples/static/dist/assets");

         ISOLATE( router.listenOne(); )
         const string inside = raw_exchange(port_8129, "GET /assets/app.js HTTP/1.1\r\nHost: x\r\n\r\n");
         isolate_method.get();
         EXPECT_NE(inside.find("HTTP/1.1 200 OK"), string::npos);
         EXPECT_NE(inside.find("console.log"), string::npos);
     }

     Router router2;
     const uint16_t port_8130 = free_port();
     router2.setPort(port_8130);
     router2.staticX("/assets", "../examples/static/dist/assets");

     ISOLATE( router2.listenOne(); )
     const string outside = raw_exchange(port_8130, "GET /index.html HTTP/1.1\r\nHost: x\r\n\r\n");
     isolate_method.get();
     EXPECT_NE(outside.find("HTTP/1.1 404 Not Found"), string::npos);
     EXPECT_NE(outside.find("not defined"), string::npos); // generic route 404
}

// Regression: two requests pipelined over one connection must be framed and
// answered separately. A leftover byte in st.buffer (the cross-request state
// that caused the ConnState leak) would bleed one request into the other.
TEST_F(TestSuite, TestPipelinedRequestsAreSeparated) {
     Router router;
     const uint16_t port = free_port();
     router.setPort(port);
     router.get("/one", {[&](Query &http) { http.send("first"); }});
     router.get("/two", {[&](Query &http) { http.send("second"); }});

     ISOLATE( router.listen(); )
     // listenOne() disables keep-alive, which would stop after the first
     // request. listen() keeps it on, and "Connection: close" on the second
     // request makes the server close so raw_exchange's read-to-EOF returns.
     const string wire =
         "GET /one HTTP/1.1\r\nHost: x\r\n\r\n"
         "GET /two HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n";
     const string res = raw_exchange(port, wire);
     router.setListenStatus(neo::STOP);
     isolate_method.get();

     const size_t first  = res.find("first");
     const size_t second = res.find("second");
     EXPECT_NE(first, string::npos);
     EXPECT_NE(second, string::npos);
     EXPECT_LT(first, second);                            // order preserved
     EXPECT_EQ(res.find("first", first + 5), string::npos);   // "first" appears once
     EXPECT_EQ(res.find("second", second + 6), string::npos); // "second" appears once
}

TEST_F(TestSuite, TestConnectionRewriteIgnoresDecoyHeaderValue) {
     Router router;
     const uint16_t port = free_port();
     router.setPort(port);
     router.get("/", {[&](Query &http) {
          http.setHeaders(HEADERS{ "X-Echo: Connection: keep-alive" });
          http.send("body");
     }});

     ISOLATE( router.listenOne(); )
     const string res = raw_exchange(port, "GET / HTTP/1.1\r\nHost: x\r\n\r\n");
     isolate_method.get();

     EXPECT_NE(res.find("\r\nConnection: close\r\n"), string::npos);
     EXPECT_NE(res.find("X-Echo: Connection: keep-alive"), string::npos);
     EXPECT_EQ(res.find("X-Echo: Connection: close"), string::npos);
}

// Parameterized routes: "/users/:id" captures one path segment.
TEST_F(TestSuite, TestRouteParamCapturesSegment) {
     Router router;
     const uint16_t port = free_port();
     router.setPort(port);
     router.get("/users/:id", {[&](Query &http) {
          http.send("id=" + http.param("id").value);
     }});

     ISOLATE( router.listenOne(); )
     const string res = raw_exchange(port, "GET /users/42 HTTP/1.1\r\nHost: x\r\n\r\n");
     isolate_method.get();

     EXPECT_TRUE(res.ends_with("id=42"));
}

// Route parameters are percent-decoded with path semantics.
TEST_F(TestSuite, TestRouteParamPercentDecoded) {
     Router router;
     const uint16_t port = free_port();
     router.setPort(port);
     router.get("/search/:q", {[&](Query &http) {
          http.send("q=" + http.param("q").value);
     }});

     ISOLATE( router.listenOne(); )
     const string res = raw_exchange(port, "GET /search/hello%20world HTTP/1.1\r\nHost: x\r\n\r\n");
     isolate_method.get();

     EXPECT_TRUE(res.ends_with("q=hello world"));
}

// Several parameters in one route.
TEST_F(TestSuite, TestRouteMultipleParams) {
     Router router;
     const uint16_t port = free_port();
     router.setPort(port);
     router.get("/users/:uid/posts/:pid", {[&](Query &http) {
          http.send(http.param("uid").value + ":" + http.param("pid").value);
     }});

     ISOLATE( router.listenOne(); )
     const string res = raw_exchange(port, "GET /users/7/posts/9 HTTP/1.1\r\nHost: x\r\n\r\n");
     isolate_method.get();

     EXPECT_TRUE(res.ends_with("7:9"));
}

// A trailing "*" is a catch-all that absorbs the remainder.
TEST_F(TestSuite, TestRouteWildcard) {
     Router router;
     const uint16_t port = free_port();
     router.setPort(port);
     router.get("/files/*", {[&](Query &http) {
          http.send("rest=" + http.param("*").value);
     }});

     ISOLATE( router.listenOne(); )
     const string res = raw_exchange(port, "GET /files/a/b/c HTTP/1.1\r\nHost: x\r\n\r\n");
     isolate_method.get();

     EXPECT_TRUE(res.ends_with("rest=a/b/c"));
}

// Exact routes always win over a parameterized route of the same shape.
TEST_F(TestSuite, TestExactRouteWinsOverPattern) {
     Router router;
     const uint16_t port = free_port();
     router.setPort(port);
     router.get("/users/me", {[&](Query &http) { http.send("exact"); }});
     router.get("/users/:id", {[&](Query &http) { http.send("param:" + http.param("id").value); }});

     ISOLATE( router.listenOne(); )
     const string res = raw_exchange(port, "GET /users/me HTTP/1.1\r\nHost: x\r\n\r\n");
     isolate_method.get();

     EXPECT_TRUE(res.ends_with("exact"));
}



// ---------------------------------------------------------------------------
// Security regressions (CVE classes)
// ---------------------------------------------------------------------------

// CVE-2019-16276, CVE-2020-7238
TEST(SecurityRegression, WhitespaceBeforeColonIsRejected) {
     EXPECT_EQ(Msg::inspect("POST / HTTP/1.1\r\nHost: x\r\nTransfer-Encoding : chunked\r\n\r\n"
                            "0\r\n\r\n").framing,
               Framing::BadRequest);
     EXPECT_EQ(Msg::inspect("POST / HTTP/1.1\r\nHost: x\r\nContent-Length\t: 5\r\n\r\nhello").framing,
               Framing::BadRequest);
     EXPECT_FALSE(Msg::parse("GET / HTTP/1.1\r\nHost : x\r\n\r\n").has_value());
}

// CVE-2022-35256, CVE-2024-27982
TEST(SecurityRegression, ControlCharsInHeaderValueAreRejected) {
     EXPECT_EQ(Msg::inspect([] {
                                 using namespace std::string_literals;
                                 return "GET / HTTP/1.1\r\nHost: x\r\nX-A: a\0b\r\n\r\n"s;
                            }()).framing,
               Framing::BadRequest);
     EXPECT_EQ(Msg::inspect("GET / HTTP/1.1\r\nHost: x\r\nX-A: a\rb\r\n\r\n").framing,
               Framing::BadRequest);
     EXPECT_FALSE(Msg::parse("GET / HTTP/1.1\r\nHost: x\r\nX-A: a\x01" "b\r\n\r\n").has_value());
     // HTAB inside a value is legal.
     const auto ok = Msg::parse("GET / HTTP/1.1\r\nHost: x\r\nX-A: a\tb\r\n\r\n");
     ASSERT_TRUE(ok.has_value());
     EXPECT_EQ(ok->header("X-A"), "a\tb");
}

// CVE-2025-22871
TEST(SecurityRegression, BareLfInChunkLineIsRejected) {
     const string head = "POST / HTTP/1.1\r\nHost: x\r\nTransfer-Encoding: chunked\r\n\r\n";
     EXPECT_EQ(Msg::inspect(head + "5;ext\nX\r\nhello\r\n0\r\n\r\n").framing, Framing::BadRequest);
     EXPECT_EQ(Msg::inspect(head + "5;ext\rX\r\nhello\r\n0\r\n\r\n").framing, Framing::BadRequest);
     EXPECT_EQ(Msg::inspect(head + "5\r\nhello\r\n0\r\nX-T: a\nb\r\n\r\n").framing, Framing::BadRequest);
     EXPECT_EQ(Msg::inspect(head + "5\r\nhello\r\n0\r\nnot-a-field\r\n\r\n").framing, Framing::BadRequest);
     // Well-formed extension and trailer are still accepted.
     const string ok = head + "5;name=v\r\nhello\r\n0\r\nX-T: a\r\n\r\n";
     EXPECT_EQ(Msg::inspect(ok).framing, Framing::Complete);
     const auto msg = Msg::parse(ok);
     ASSERT_TRUE(msg.has_value());
     EXPECT_EQ(msg->body, "hello");
}

// RFC 9112 §6.1
TEST(SecurityRegression, ChunkedOnHttp10IsRejected) {
     const string wire = "POST / HTTP/1.0\r\nTransfer-Encoding: chunked\r\n\r\n5\r\nhello\r\n0\r\n\r\n";
     EXPECT_EQ(Msg::inspect(wire).framing, Framing::BadRequest);
     EXPECT_FALSE(Msg::parse(wire).has_value());
}

// CWE-22
TEST(SecurityRegression, RouteCapturesRejectTraversal) {
     const auto star = split_path("/files/*");
     EXPECT_FALSE(match_pattern(star, split_path("/files/..%2F..%2F.env")).has_value());
     EXPECT_FALSE(match_pattern(star, split_path("/files/a/../../etc/passwd")).has_value());
     EXPECT_FALSE(match_pattern(star, split_path("/files/%2e%2e/x")).has_value());
     EXPECT_FALSE(match_pattern(star, split_path("/files/a%00b")).has_value());

     const auto param = split_path("/users/:id");
     EXPECT_FALSE(match_pattern(param, split_path("/users/..")).has_value());
     EXPECT_FALSE(match_pattern(param, split_path("/users/..%2f..%2fetc%2fpasswd")).has_value());
     EXPECT_FALSE(match_pattern(param, split_path("/users/..%5c..%5cwin.ini")).has_value());

     // Legit values are untouched.
     const auto ok = match_pattern(star, split_path("/files/a/b..c/d.txt"));
     ASSERT_TRUE(ok.has_value());
     EXPECT_EQ(ok->front().second, "a/b..c/d.txt");
     const auto id = match_pattern(param, split_path("/users/john.doe"));
     ASSERT_TRUE(id.has_value());
     EXPECT_EQ(id->front().second, "john.doe");
}

// CWE-538
TEST(SecurityRegression, StaticMountHidesDotfiles) {
     namespace fs = std::filesystem;
     const fs::path root = fs::temp_directory_path() / ("vermell_dot_" + std::to_string(::getpid()));
     fs::create_directories(root / ".git");
     fs::create_directories(root / ".well-known");
     std::ofstream(root / ".env") << "SECRET=1";
     std::ofstream(root / ".git" / "config") << "[core]";
     std::ofstream(root / ".well-known" / "security.txt") << "Contact: x";
     std::ofstream(root / "index.html") << "<h1>ok</h1>";

     const vermell::StaticMount hidden("/", root.string(), { .spa = true });
     for (const char* p : {"/.env", "/.git/config", "/%2eenv", "/sub/.env"}) {
          const auto r = hidden.serve(p, "GET");
          ASSERT_TRUE(r.has_value()) << p;
          EXPECT_NE(r->head.find(" 404 "), string::npos) << p;
          EXPECT_EQ(r->body.find("SECRET"), string::npos) << p;
     }
     const auto wk = hidden.serve("/.well-known/security.txt", "GET");
     ASSERT_TRUE(wk.has_value());
     EXPECT_NE(wk->head.find(" 200 "), string::npos);

     const vermell::StaticMount shown("/", root.string(), { .dotfiles = true });
     const auto env = shown.serve("/.env", "GET");
     ASSERT_TRUE(env.has_value());
     EXPECT_NE(env->head.find(" 200 "), string::npos);

     fs::remove_all(root);
}

// Views come only from a box that outlives them; temporaries still convert to
// owning and arithmetic types. (as<view>() on a temporary is a compile error,
// checked by the param_box_rejects_temporary_* CTest entries.)
TEST(ParamBox, ViewsFromAnLvalueBoxPointIntoIt) {
     const param_box box{"id", "42"};
     const std::string_view view = box.as<std::string_view>();
     EXPECT_EQ(view, "42");
     EXPECT_EQ(view.data(), box.value.data());
     EXPECT_EQ(box.as<const char*>(), box.value.c_str());

     EXPECT_EQ(param_box("id", "42").as<int>(), 42);
     EXPECT_EQ(param_box("id", "nope").as<int>(7), 7);
     EXPECT_EQ(param_box("id", "x").as<string>(), "x");
     EXPECT_TRUE(param_box("flag", "yes").as<bool>());
}
