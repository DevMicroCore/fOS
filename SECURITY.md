# Security Policy

## Supported Versions

Only the latest release of **fOS** receives security updates and fixes. Please ensure you are running an up-to-date build (note that older precompiled binaries in `firmware/` may not include recent security or TLS fixes).

| Version | Supported          |
| ------- | ------------------ |
| 4.1.x   | :white_check_mark: |
| < 4.1   | :x:                |

## Security Scope

We take the security of fOS and user data seriously. Please report vulnerabilities especially in the following areas:

- **Credential Storage:** Bypassing or weakening device-bound encryption for saved Wi-Fi and email (IMAP/POP3/SMTP) credentials.
- **App Permissions & Sandboxing:** `fScript` VM escapes, unauthorized read/write access outside permitted folders, or tampering with the protected `/system` directory.
- **Network & TLS:** Certificate validation flaws, unencrypted credential transmission, or App Store / OTA update tampering.
- **Firmware & Recovery:** Unauthorized code execution during SD-staged OTA updates or recovery boot.

## Reporting a Vulnerability

**Please do not report security vulnerabilities through public GitHub Issues.**

Instead, please report them privately directly through GitHub:

1. Go to the **Security** tab of this repository (`https://github.com/DevMicroCore/fOS/security`).
2. Click **Report a vulnerability** to open a private security advisory.

### What to Include
To help reproduce and fix the issue quickly, please include:
- Affected board (**CrowPanel 7" ESP32-S3** or **Waveshare 7" ESP32-P4**) and fOS version
- A clear description of the vulnerability and potential impact
- Step-by-step instructions or a proof-of-concept (`fScript` snippet, configuration, etc.)

### Response Timeline
- **Acknowledgment:** Within 7 days of your report.
- **Resolution & Disclosure:** We will coordinate with you to verify a fix before any public disclosure or release notes are published.
