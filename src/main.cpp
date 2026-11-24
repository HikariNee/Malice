#include <uvw.hpp>
#include <print>

auto handle(const uvw::listen_event&, uvw::tcp_handle& srv) -> void
{
  auto client = srv.parent().resource<uvw::tcp_handle>();

  client->on<uvw::end_event>([](const uvw::end_event &, uvw::tcp_handle &client) { client.close(); });
  client->on<uvw::data_event>([](const uvw::data_event &event, uvw::tcp_handle &client) {
      if (event.length > 1026) {
	std::println("Fucked up message sent. Closing connection.");
	client.close();
	return;
      }

      std::println("{}", std::string{event.data.get(), event.length});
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

