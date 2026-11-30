# Anonymous mismatch report intake

This prototype accepts uploads without player accounts or API tokens.
The only public route should be HTTPS POST /v1/reports. Do not expose the
Python listener or the storage directory directly to the internet.

## Deployment

- Run the service as an unprivileged dedicated user on a private host:
  python intake.py --storage /path/to/private/reports --port 8787
- Keep the report storage outside any web root and deny other local users
  access. The service has no GET/list/download route. Developers retrieve
  reports privately via their existing authenticated server access.
- Put a production TLS reverse proxy in front of the loopback listener.
  Permit only POST /v1/reports; require valid HTTPS, buffer uploads, cap
  the request at 32 MiB, enforce per-client request and connection limits,
  use short request/idle timeouts, and reject other routes.
- Application logs contain no source IPs or report text. The TLS proxy can
  still observe IPs; set a privacy-appropriate logging/retention policy.
- Default intake accepts only filtered metadata. Set --allow-full only
  if you want potentially sensitive raw saves/commands/logs and have
  a retention and access-control policy. Treat uploads as untrusted data:
  never execute them or automatically load uploaded saves in the game.
- Default storage limit is 1 GiB, 10,000 reports and 30 submissions/minute
  across the process. Duplicate content is stored once. These limits are
  defense in depth, not a substitute for proxy rate limits and monitoring.
  Purge aged reports using a documented administrator-managed retention
  policy. There is no automated deletion in this prototype.
- Configure report-intake.json in the installed PrivateLANRecovery folder,
  or in the drop-in package before generating its manifest. Example:
  {"endpoint":"https://YOUR-OWN-HOST/v1/reports","allowFullState":false}
  Keep allowFullState false unless the receiver explicitly allows it.
  The endpoint is ordinary public configuration, not a credential.
- The client requires HTTPS, does not follow redirects or use default
  Windows credentials, and asks for confirmation before each send.
  It displays a receipt on success and retains local archives on failure.

No actual public hosting is provisioned by these files. The shipped
configuration is blank so nothing is sent until the developer configures
a destination. A hosting decision, trusted TLS certificate, proxy hardening,
and a real external end-to-end HTTPS test remain release requirements.

## Tests

python test_intake.py
python test_real_exports.py <folder-containing-exported-test-zips>

The second test sends existing synthetic/test-generated reports only to a
temporary loopback receiver. No public endpoint or private repository is
contacted.
