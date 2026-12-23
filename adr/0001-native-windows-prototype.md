# 0001. Native Windows prototype

Status: Proposed

COSMOS must ship as one executable and reuse an existing MSYS2 SSH and YubiKey setup. The first milestone needs a realistic desktop UI and a way to test its behavior without reaching a real server.

Build a C++20 Win32 executable with Direct2D for drawing, DirectWrite for text and the Windows notification area for background status. Compile artwork into the executable and link the C++ library statically. Keep the native prototype in `prototypes/native` while the design is under review.

Keep demo and live inventories separate. Only live mode starts MSYS2 processes. Use the selected login shell to run the existing OpenSSH client with fixed monitoring commands. Leave identity, key trust and token policy with MSYS2. Poll from a worker so SSH delays cannot block window input.

This choice keeps deployment small and avoids a bundled runtime. It also makes COSMOS responsible for keyboard navigation, accessibility, DPI scaling and device recovery. A user whose token requires a touch for each signature may prefer manual checks or longer intervals. Validate that workflow before committing to a background polling policy.

Review the [prototype](../prototypes/native/README.md) and [release criteria](../docs/plan.md) before accepting this decision.
