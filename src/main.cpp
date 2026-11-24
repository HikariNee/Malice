#include <uvw.hpp>
#include <print>
#include <uriparser/Uri.h>

// TODO: global string allocator thingy. use a mutable std::string for now.
std::string g_buf;

// SAFETY: If you're not me, do not use this.
auto uri_to_string_view(const UriTextRangeStructA& data) -> std::string_view
{
  if (!data.afterLast && !data.first) {
    return "";
  }

  if (!data.afterLast) {
    return std::string_view{data.first};
  }

  return std::string_view{data.first, static_cast<std::size_t>(data.afterLast - data.first)};
}

auto handle(const uvw::listen_event&, uvw::tcp_handle& srv) -> void
{
  auto client = srv.parent().resource<uvw::tcp_handle>();

  client->on<uvw::end_event>([](const uvw::end_event &, uvw::tcp_handle &client) { client.close(); });
  client->on<uvw::data_event>([](const uvw::data_event &event, uvw::tcp_handle &client) {

      if (event.length == 0) {
	std::println("Fucked up message sent. Closing connection.");
	client.close();
	return;
      }
 
      std::println("{}", std::string{event.data.get(), event.length});

      // Check if the data we got is terminated.
      bool is_terminated = (event.data[event.length - 1] == '\n' && event.data[event.length - 2] == '\r') ? true : false;
    
      if (!is_terminated) {
	g_buf += std::string{event.data.get(), event.length};
	client.read();
	return;
      }
      
      // Null terminate the string for uriparser.
      if (is_terminated) g_buf += std::string{event.data.get(), event.length - 2};

      if (g_buf.length() > 1024) {
	std::println("Received a URI > 1024 bytes. Rejecting.");
	client.close();
	return;
      }

      g_buf += '\0';

      UriUriA uri;
      const char* error_position;
      if (uriParseSingleUriA(&uri, g_buf.data(), &error_position) != URI_SUCCESS) {
	std::println("Fuck kinda (y)URI did you give me?", g_buf);
	client.close();
	return;
      }
      
      // A request is to be rejected if 
      // 1) Scheme is not gemini
      // 2) contains a fragment portion
      // 3) contains a user_info portion
      if (uri_to_string_view(uri.scheme) != "gemini"
	  || uri_to_string_view(uri.fragment) != ""
	  || uri_to_string_view(uri.userInfo) != "")
      {
	std::println("URI not formed according to specification.");
	client.close();
	return;
      }
      
      // TODO: add the response stuff.
      
      client.close();
      uriFreeUriMembersA(&uri);
      });

  srv.accept(*client);
  client->read();
}

auto main() -> int
{
  auto loop = uvw::loop::get_default();
  auto tcp  = loop->resource<uvw::tcp_handle>();

  tcp->on<uvw::error_event>([](const uvw::error_event&, uvw::tcp_handle&){ return 0; });
  tcp->on<uvw::listen_event>(handle);
  tcp->bind("0.0.0.0", 1965);
  tcp->listen();

  loop->run();
}

