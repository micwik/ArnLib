Test-only self-signed certificate and private key for ArnUtest2 (own server certificate
tests). Never use them for anything else, the private key is public in this repository.
Generated with:
  openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes \
      -keyout test.key.pem -out test.cert.pem -days 36500 -subj "/CN=ArnUtest2 test only"
