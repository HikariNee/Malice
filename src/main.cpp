#include <uvw.hpp>
#include <print>
#include <uriparser/Uri.h>
#include <wolfssl/options.h>
#include <wolfssl/ssl.h>

// TODO: global string allocator thingy. use a mutable std::string for now.
std::string g_buf;

struct WolfContext {
  WOLFSSL_CTX* ctx;

  WolfContext()
  {
    wolfSSL_Init();
    this->ctx = wolfSSL_CTX_new(wolfTLSv1_2_server_method());

    if (!this->ctx) throw std::runtime_error("WolfSSL could not be initialized.");
  }

  auto load_certificate(const std::string& path)
  {
    if (wolfSSL_CTX_use_certificate_file(this->ctx, path.c_str(), SSL_FILETYPE_PEM) != SSL_SUCCESS) {
      throw std::runtime_error("Failed to load certificate.. is the path correct?");
    }
  }

  auto load_key(const std::string& path)
  {
    if (wolfSSL_CTX_use_PrivateKey_file(this->ctx, path.c_str(), SSL_FILETYPE_PEM) != SSL_SUCCESS) {
      throw std::runtime_error("Failed to load private key.. is the path correct?");
    }
  }

  ~WolfContext()
  {
    wolfSSL_Cleanup();
    wolfSSL_CTX_free(this->ctx);
  }
};

struct Connection {
  enum class TLS_State { IS_SHAKING_HANDS, ACTIVE, CLOSED };
  std::shared_ptr<uvw::tcp_handle> handle;
  std::vector<char> recv_buf;
  std::vector<char> write_buf;
  TLS_State state = TLS_State::IS_SHAKING_HANDS;
  
  WOLFSSL* ssl;

  Connection(std::shared_ptr<uvw::tcp_handle> handle, std::shared_ptr<WolfContext> context) : handle(handle)
  {
    this->ssl = wolfSSL_new(context->ctx);

    if (!this->ssl)
      throw std::runtime_error("Could not create a WOLFSSL object.");
    
    wolfSSL_SetIOWriteCtx(this->ssl, this);
    wolfSSL_SetIOReadCtx(this->ssl, this);
    wolfSSL_set_accept_state(this->ssl);

    wolfSSL_SSLSetIORecv(this->ssl, [](WOLFSSL* ssl, char* buf, int sz, void* ctx) -> int {
      Connection* conn = reinterpret_cast<Connection*>(ctx);	
      auto size = conn->recv_buf.size() <= sz ? size : sz;

      if (size == 0)
	return WOLFSSL_CBIO_ERR_WANT_READ;

      memcpy(buf, conn->recv_buf.data(), size);
      conn->recv_buf.erase(conn->recv_buf.begin(), conn->recv_buf.begin() + size);

      return size;
    });

    wolfSSL_SSLSetIOSend(this->ssl, [](WOLFSSL* ssl, char* buf, int sz, void* ctx) -> int {
      Connection* conn = reinterpret_cast<Connection*>(ctx);
      auto size = conn->write_buf.size() <= sz ? size : sz;

      if (size == 0)
	return WOLFSSL_CBIO_ERR_WANT_WRITE;

      memcpy(conn->write_buf.data(), buf, size);
      conn->write_buf.erase(conn->write_buf.begin(), conn->write_buf.begin() + size);

      return size;
    });
  }

  ~Connection()
  {
    wolfSSL_free(ssl);
  }
};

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
  auto context = srv.data<WolfContext>();
  client->data(std::make_shared<Connection>(client, context));

  client->on<uvw::end_event>([](const uvw::end_event &, uvw::tcp_handle &client) { client.close(); });
  client->on<uvw::data_event>([](const uvw::data_event &event, uvw::tcp_handle &client) {
    auto conn = client.data<Connection>();
    conn->recv_buf.insert(conn->recv_buf.begin(), event.data.get(), event.data.get() + event.length);
    std::println("{}", conn->recv_buf);

    if (conn->state == Connection::TLS_State::IS_SHAKING_HANDS) {
      // TODO: fill this stuff in tomorrow.
      conn->state == Connection::TLS_State::ACTIVE;
      return;
    }

    return;
  });

  srv.accept(*client);
  client->read();
}

auto main() -> int
{
  auto loop = uvw::loop::get_default();
  auto tcp  = loop->resource<uvw::tcp_handle>();

  tcp->data(std::make_shared<WolfContext>());

  std::shared_ptr<WolfContext> data = tcp->data<WolfContext>();
  data->load_certificate("test-cert/cert.pem");
  data->load_key("test-cert/key.pem");
  data = nullptr;

  tcp->on<uvw::error_event>([](const uvw::error_event&, uvw::tcp_handle&){ return 0; });
  tcp->on<uvw::listen_event>(handle);
  tcp->bind("0.0.0.0", 1965);
  tcp->listen();

  loop->run();
}

