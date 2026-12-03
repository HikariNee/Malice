use fluent_uri::{Uri};
use thiserror::Error;
use tokio::{io::{AsyncBufReadExt, AsyncRead,BufReader}, net::TcpListener};
use std::{sync::Arc};
use anyhow::{anyhow, Result};
use tokio_native_tls::{TlsAcceptor, native_tls::{self, Identity}};

#[derive(Error, Debug)]
pub enum ConnectionError {
    #[error("Stream EOF")]
    StreamClosed,
    #[error("Invalid Input")]
    InvalidInput,
}

async fn serve<S>(mut stream: BufReader<S>) -> Result<(), anyhow::Error>
    where S: AsyncRead + Unpin
{
    let mut buf: String = String::new();
    let bytes_read = stream.read_line(&mut buf).await?;
    
    if !buf.ends_with("\r\n") || bytes_read == 0 {
        return Err(anyhow!(ConnectionError::StreamClosed));
    }
   
    let Ok(uri) = Uri::parse(buf) else {
        return Err(anyhow!(ConnectionError::InvalidInput));
    };

    if uri.has_fragment() 
        || uri.authority().is_some_and(|a| a.has_userinfo())
        || uri.scheme().as_str() != "gemini"
    {
        return Err(anyhow!(ConnectionError::InvalidInput));
    }

    Ok(())
}

#[tokio::main]
async fn main() -> Result<(), anyhow::Error> {
    let data: Vec<u8> = std::fs::read("test-cert/cert.pem")?;
    let key: Vec<u8> = std::fs::read("test-cert/key.pem")?;

    let ident = Identity::from_pkcs8(&data, &key)?;
    let acceptor = native_tls::TlsAcceptor::new(ident)?;
    let acceptor = Arc::new(TlsAcceptor::from(acceptor));

    let listener = TcpListener::bind("127.0.0.1:1965").await?;
    loop {
        match listener.accept().await {
            Ok((_stream, addr)) => {
                let acceptor = acceptor.clone();
                tokio::spawn(async move {
                    // TODO: remove unwrap and handle this more gracefully.
                    let stream = acceptor.accept(_stream).await.unwrap();
                    let reader = BufReader::new(stream);
                    println!("Connection from {}", addr);
                    serve(reader).await.unwrap()
                });
            },

            Err(e) => println!("Could not get client: {:?}", e),
        }
    }
}
