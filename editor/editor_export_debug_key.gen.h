// Clé de mise au point des exports Android de MEX : une clé RSA de 2048 bits et son certificat
// auto-signé (« MEX Debug », valable 30 ans), créés une fois avec OpenSSL :
//   openssl genrsa -traditional -out debug.key 2048
//   openssl req -new -x509 -key debug.key -out debug.crt -days 10950 -sha256 -subj "/CN=MEX Debug/O=MEX/C=CD"
// Comme la clé « debug » du SDK Android, elle est publique : elle sert à installer un jeu pour
// l'essayer ou le partager. Pour publier un jeu, créez votre propre clé (Exporter > Android).
#pragma once

static const char *MEX_ANDROID_DEBUG_KEY =
	"-----BEGIN RSA PRIVATE KEY-----\n"
	"MIIEogIBAAKCAQEAptLzSDQ0gik2NxTaRi8PmrbGfDY8109IV5VZC4WxV7vi4t+g\n"
	"vGVyU+g0jxZVVeRsgnu5XC/zsr6HJOarC4s/FTOrdDFF3EKzAjrpJf8z/aM3mh8s\n"
	"n8x0AY3btbjxg0V1IzWYRVLgouLDfI+VsJRH0CLik607MY+C8vM6Qv/s8csa0HmZ\n"
	"TY2ddNeqtix1S67VCODuwv4hMOo6OpVFMw75JWf/whaY0WrKpDDFZysX3QcinqB2\n"
	"cD9dHEYyxcNlGPHlj7TDrnlgr4+F2f3Xi+3VEE3NguwiG5EaMu3XBAT8hbGsDSKV\n"
	"9HpmYcbrHYLQ9v56YSQ/L4QFpfs5GCvQ78JWLQIDAQABAoIBAAcJJpGJAh3rNwoj\n"
	"qwECwxm3U6+xaed6xIZNGjBONyiIGA2ReOn5LVU0meLfAkJZG+p05WBp9VE4j+KS\n"
	"h+w4tzRhtX11Bok/luUlLugXV03/MD0jy3IB4XKfVQDZB/aNW19cx0tFL4wvHCeI\n"
	"trt3xX+VuRCZYcG5V8B/WZmxyYB5CuqvcFwalXSYDP8eoD4D7gbrJ2Bu8ibgxz1c\n"
	"LrD7kqwDg267ujuUG5czBOsDlaBVdgDGMbWALjQWUgB8aS7VtSBeQIT4hy0UngyB\n"
	"Kj7hFWZVQLVWZ64ntjgQv08lRNiHFBayfR+HDRyFZLbeo2vG/mUrj2H8kPp5psbg\n"
	"XkmlQVECgYEA4sl4+2WEqVTjDfwTc3FJX4GSwyOyIVKndFgGXUM3ey41fkkKbr/x\n"
	"oO/jGYgtsVped652Osud1mXCw87BR4Mxsb0t3Xk9MvTFnS28sAVctjSl3DArFab5\n"
	"ZUaBuxBJDDCzzII8tFqHNa9ZkmGFr20xQh3eZ0LfUFu91uWBLi8PZP8CgYEAvFAj\n"
	"h7hXWbY62wtEaYcF3zinnQbQwvDiQK98YJrK7YSEbr2p5fbz3jDpoa4KTs6w+Obi\n"
	"gDWu5AxqawAL9sEzDddmleLkXKGdiD6qfFxlAgPK2zmkzE+Z5RsyvjsuyaLMiujC\n"
	"s9iLZbcC57bcr/LLKoo5Mi17T39YT/7g/PZ16NMCgYBfqDFygHh7YAXBcVDXAbK8\n"
	"KRA5ZQYOjil5pmNQ1ThCqdQAZ1iSLD4D7wswSsNTKlXsT1cpJ5d0xklng/78ZfcB\n"
	"DFWbNDc/FgWAbblH2Ysog35uKJcTs/E/6YRw3cah8Kz2Fvz56bFcUJEMcDwOKZV8\n"
	"WNLlZUyCPaAOU5GwZEMvCwKBgDnnioVZMcLsPfzM4iRw2GVjTmcCiX7oAypQy7YI\n"
	"4w1WCkLjHzMPVL2l3LFSiujgtZpTpKI336dQCgkM4qDll4VSDsFYG1BAgeg7HMFQ\n"
	"x95uvBndB8erUm8Yheno2OI3pR2xpO0YUQTd2Y7Ws9WGmuJhzmSXh6tSRR2UCiq+\n"
	"vlLxAoGALRxLTl0ASicNtWoDOqjJbgDiyIjP8HDupOs28c3n2a8CIceGXbPo64ZN\n"
	"i/5LAmXPoObER/Lcw+2wSUw8jPtLWnJjXIZv8FpaIuuInaJr9UaQvZsB1mBmlmYO\n"
	"SVvi/gB2LDoLbdRM+L57tK3DpIVRm5nB9Q7ArQzMz2lmPU7e/PA=\n"
	"-----END RSA PRIVATE KEY-----\n";

static const char *MEX_ANDROID_DEBUG_CERT =
	"-----BEGIN CERTIFICATE-----\n"
	"MIIDQTCCAimgAwIBAgIUTC1P2tvwbeLciJ0eqsovR/uxf6AwDQYJKoZIhvcNAQEL\n"
	"BQAwLzESMBAGA1UEAwwJTUVYIERlYnVnMQwwCgYDVQQKDANNRVgxCzAJBgNVBAYT\n"
	"AkNEMCAXDTI2MTEyODA5NDY1NloYDzIwNTYxMTIwMDk0NjU2WjAvMRIwEAYDVQQD\n"
	"DAlNRVggRGVidWcxDDAKBgNVBAoMA01FWDELMAkGA1UEBhMCQ0QwggEiMA0GCSqG\n"
	"SIb3DQEBAQUAA4IBDwAwggEKAoIBAQCm0vNINDSCKTY3FNpGLw+atsZ8NjzXT0hX\n"
	"lVkLhbFXu+Li36C8ZXJT6DSPFlVV5GyCe7lcL/Oyvock5qsLiz8VM6t0MUXcQrMC\n"
	"Oukl/zP9ozeaHyyfzHQBjdu1uPGDRXUjNZhFUuCi4sN8j5WwlEfQIuKTrTsxj4Ly\n"
	"8zpC/+zxyxrQeZlNjZ1016q2LHVLrtUI4O7C/iEw6jo6lUUzDvklZ//CFpjRasqk\n"
	"MMVnKxfdByKeoHZwP10cRjLFw2UY8eWPtMOueWCvj4XZ/deL7dUQTc2C7CIbkRoy\n"
	"7dcEBPyFsawNIpX0emZhxusdgtD2/nphJD8vhAWl+zkYK9DvwlYtAgMBAAGjUzBR\n"
	"MB0GA1UdDgQWBBRGNFHO0RBTk5GwhybBcuuTq2QJUzAfBgNVHSMEGDAWgBRGNFHO\n"
	"0RBTk5GwhybBcuuTq2QJUzAPBgNVHRMBAf8EBTADAQH/MA0GCSqGSIb3DQEBCwUA\n"
	"A4IBAQBeSVDtoO5vI5aDq/tEFPiKX/+nnQp7y21f8ivocfFGYJOYqOA9kVCaaYx4\n"
	"dNF5mSSUnegTJbge/ps1To14XTcwqeV8m0N5Jlsgqvt+3lLTj3k7M/xjHN6kybO4\n"
	"px41dTv4F/GDQ89BMclCpNB6ZHHozNiDmE8tvoWYSwSqf/qCDfHmojWmaYUUHBOs\n"
	"DMhssjXZpVb7Asfj8bZBmUko7sf7O8vvHx7shofT9gbXUkRKJO3dU2AFV8Ppz7vf\n"
	"pLTvbgS7MhHUMs6sLgX6z+eb2n5jtQjMomSi8vmgFKPIz3L0LhA73lNfbWv9IOS0\n"
	"LQS1BRkHIa8asD9mwPPJY2StePpg\n"
	"-----END CERTIFICATE-----\n";
