Test-only self-signed certificates and private keys for the ArnLib tests. Never use them for
anything else, the private keys are public in this repository.
- test.*: own server certificate (ArnUtest2, ArnFTest1). Generated with:
  openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes \
      -keyout test.key.pem -out test.cert.pem -days 36500 -subj "/CN=ArnUtest2 test only"
- attacker.*: certificate of the man in the middle proxy (ArnUtest2 UtMitm). Generated with:
  openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes \
      -keyout attacker.key.pem -out attacker.cert.pem -days 36500 -subj "/CN=ArnUtest2 attacker test only"
