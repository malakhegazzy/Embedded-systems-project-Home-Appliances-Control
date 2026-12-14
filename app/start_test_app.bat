@echo off
setlocal
echo Starting local test server for TM4C123 Smart Home Test Console...
echo Opening http://localhost:8080/test_app.html in your browser...
echo Press Ctrl+C in this window to stop the server.
echo.
start "" "http://localhost:8080/test_app.html"
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
  "$root = '%~dp0'; " ^
  "$listener = New-Object System.Net.HttpListener; " ^
  "$listener.Prefixes.Add('http://localhost:8080/'); " ^
  "$listener.Start(); " ^
  "Write-Host 'Serving' $root 'at http://localhost:8080/test_app.html'; " ^
  "try { while ($listener.IsListening) { " ^
    "$ctx = $listener.GetContext(); " ^
    "$rel = $ctx.Request.Url.AbsolutePath.TrimStart('/'); " ^
    "if ([string]::IsNullOrEmpty($rel)) { $rel = 'test_app.html'; } " ^
    "$file = Join-Path $root $rel; " ^
    "if (Test-Path $file -PathType Leaf) { " ^
      "$bytes = [IO.File]::ReadAllBytes($file); " ^
      "if ($file.EndsWith('.html')) { $ctx.Response.ContentType = 'text/html; charset=utf-8'; } " ^
      "$ctx.Response.ContentLength64 = $bytes.Length; " ^
      "$ctx.Response.OutputStream.Write($bytes, 0, $bytes.Length); " ^
    "} else { $ctx.Response.StatusCode = 404; } " ^
    "$ctx.Response.OutputStream.Close(); " ^
  "} } finally { $listener.Stop(); }"
