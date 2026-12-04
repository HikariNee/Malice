use fluent_uri::{Uri};
use thiserror::Error;
use tokio::{io::{AsyncBufReadExt, AsyncRead, AsyncWrite, BufReader, AsyncWriteExt}, net::TcpListener};
use std::{env, path::Path, sync::Arc};
use anyhow::{anyhow, Result};
use tokio_native_tls::{TlsAcceptor, TlsStream, native_tls::{self, Identity}};

#[derive(Error, Debug)]
pub enum ConnectionStatus {
    #[error("Stream EOF")]
    StreamClosed,
    #[error("Invalid Input")]
    InvalidInput,
    #[error("Current working directory non-existent")]
    CwdMissing,
}

async fn serve<S>(mut stream: TlsStream<S>) -> Result<(), anyhow::Error>
    where S: AsyncRead + Unpin + AsyncWrite + AsyncWriteExt
{
    let mut bufread = BufReader::new(&mut stream);
    let mut buf: String = String::new();
    let bytes_read = bufread.read_line(&mut buf).await?;
    
    if !buf.ends_with("\r\n") || bytes_read == 0 {
        return Err(anyhow!(ConnectionStatus::StreamClosed));
    }
    
    // remove the /r/n characters
    buf.truncate(buf.len() - 2);

    let Ok(uri) = Uri::parse(buf) else {
        return Err(anyhow!(ConnectionStatus::InvalidInput));
    };

    if uri.has_fragment() 
        || uri.authority().is_some_and(|a| a.has_userinfo())
        || uri.scheme().as_str() != "gemini"
    {
        return Err(anyhow!(ConnectionStatus::InvalidInput));
    }
    
    if uri.path().is_empty() || uri.path() == "/" {
        let file_to_serve = std::fs::read("index.gmi")?;
        stream.write_all(&[b"20 text/gemini \r\n", file_to_serve.as_slice()].concat()).await?;
    } else {
        let cwd = env::current_dir()?;
        let path = Path::new::<str>(uri.path().as_ref()).strip_prefix("/")?;
        println!("{:?}", cwd.as_path().join(path));
        let file_to_serve = std::fs::read(cwd.as_path().join(path));

        match file_to_serve {
            Ok(content) => { stream.write_all(&[b"20 text/gemini\r\n", content.as_slice()].concat()).await?; },
            Err(_) => { stream.write_all(b"51 not found \r\n").await?; }
        }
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
                    println!("Connection from {}", addr);
                    serve(stream).await.unwrap()
                });
            },

            Err(e) => println!("Could not get client: {:?}", e),
        }
    }
}
