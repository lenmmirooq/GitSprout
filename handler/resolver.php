<?php

declare(strict_types=1);

header('Content-Type: application/json; charset=utf-8');
header('X-Content-Type-Options: nosniff');

final class GitSproutRequestHandler
{
    private const ALLOWED_METHODS = ['GET', 'POST'];
    private const CACHE_TTL_SECONDS = 300;
    private string $cacheDir;

    public function __construct(string $cacheDir = __DIR__ . '/cache')
    {
        $this->cacheDir = rtrim($cacheDir, '/');
        if (!is_dir($this->cacheDir)) {
            mkdir($this->cacheDir, 0750, true);
        }
    }

    public function handle(): void
    {
        $method = $_SERVER['REQUEST_METHOD'] ?? 'GET';

        if (!in_array($method, self::ALLOWED_METHODS, true)) {
            $this->sendJson(405, ['error' => 'Method Not Allowed']);
            return;
        }

        try {
            $payload = $this->parseInput($method);
            $repo = $this->normalizeRepository($payload['repo'] ?? '');
            $format = $this->validateFormat($payload['format'] ?? 'json');

            $cacheKey = hash('sha256', "{$repo}:{$format}");
            $cached = $this->readCache($cacheKey);

            if ($cached !== null) {
                $this->sendJson(200, [
                    'status' => 'ok',
                    'source' => 'cache',
                    'repository' => $repo,
                    'data' => $cached,
                ]);
                return;
            }

            $events = $this->fetchRepositoryEvents($repo, $format);
            $this->writeCache($cacheKey, $events);

            $this->sendJson(200, [
                'status' => 'ok',
                'source' => 'live',
                'repository' => $repo,
                'data' => $events,
            ]);
        } catch (InvalidArgumentException $e) {
            $this->sendJson(400, ['error' => $e->getMessage()]);
        } catch (RuntimeException $e) {
            $this->sendJson(502, ['error' => $e->getMessage()]);
        }
    }

    /**
     * Extracts parameters from query string (GET) or JSON/form body (POST).
     *
     * @return array<string, mixed>
     */
    private function parseInput(string $method): array
    {
        if ($method === 'GET') {
            return $_GET;
        }

        $rawBody = file_get_contents('php://input');
        if ($rawBody !== false && $rawBody !== '') {
            $decoded = json_decode($rawBody, true);
            if (json_last_error() === JSON_ERROR_NONE && is_array($decoded)) {
                return $decoded;
            }
        }

        return $_POST;
    }

    /**
     * Accepts "owner/repo" or "https://github.com" and sanitizes it.
     */
    private function normalizeRepository(string $input): string
    {
        $trimmed = trim($input);
        if ($trimmed === '') {
            throw new InvalidArgumentException('Missing required "repo" parameter.');
        }

        // Strip full GitHub URL prefix if provided
        $cleaned = preg_replace('#^https?://(www\.)?github\.com/#i', '', $trimmed) ?? $trimmed;
        $cleaned = rtrim($cleaned, '/');
        $cleaned = preg_replace('#\.git$#i', '', $cleaned) ?? $cleaned;

        // Strictly allow valid GitHub owner/repo characters to prevent injection
        if (!preg_match('/^[a-zA-Z0-9_.-]+\/[a-zA-Z0-9_.-]+$/', $cleaned)) {
            throw new InvalidArgumentException('Invalid repository format. Expected "owner/repo".');
        }

        return $cleaned;
    }

    private function validateFormat(string $format): string
    {
        $normalized = strtolower(trim($format));
        if (!in_array($normalized, ['json', 'gource'], true)) {
            throw new InvalidArgumentException('Unsupported format. Use "json" or "gource".');
        }

        return $normalized;
    }

    /**
     * Fetches commit history via GitHub Atom feed (no API token required)
     * or delegates to a local binary/CLI parser.
     *
     * @return array<int, array<string, mixed>>|string
     */
    private function fetchRepositoryEvents(string $repo, string $format): array|string
    {
        $feedUrl = "https://github.com{$repo}/commits.atom";

        $ch = curl_init($feedUrl);
        if ($ch === false) {
            throw new RuntimeException('Failed to initialize HTTP client.');
        }

        curl_setopt_array($ch, [
            CURLOPT_RETURNTRANSFER => true,
            CURLOPT_FOLLOWLOCATION => true,
            CURLOPT_TIMEOUT => 10,
            CURLOPT_USERAGENT => 'GitSprout-RequestHandler/1.0',
            CURLOPT_HTTPHEADER => ['Accept: application/atom+xml'],
        ]);

        $response = curl_exec($ch);
        $httpCode = (int) curl_getinfo($ch, CURLINFO_HTTP_CODE);
        curl_close($ch);

        if ($response === false || $httpCode !== 200) {
            throw new RuntimeException("Unable to fetch repository feed (HTTP {$httpCode}).");
        }

        return $this->parseAtomToEvents((string) $response, $format);
    }

    /**
     * Converts GitHub Atom entries into structured JSON events or Gource log lines.
     *
     * @return array<int, array<string, mixed>>|string
     */
    private function parseAtomToEvents(string $xmlContent, string $format): array|string
    {
        libxml_use_internal_errors(true);
        $xml = simplexml_load_string($xmlContent);
        if ($xml === false) {
            throw new RuntimeException('Failed to parse repository commit feed.');
        }

        $events = [];
        $gourceLines = [];

        foreach ($xml->entry as $entry) {
            $timestamp = strtotime((string) $entry->updated) ?: time();
            $author = trim((string) ($entry->author->name ?? 'unknown'));
            $title = trim((string) $entry->title);
            $link = (string) ($entry->link['href'] ?? '');
            $sha = basename(parse_url($link, PHP_URL_PATH) ?: '');

            if ($format === 'gource') {
                $gourceLines[] = "{$timestamp}|{$author}|M|/{$sha}";
            } else {
                $events[] = [
                    'timestamp' => $timestamp,
                    'author' => $author,
                    'message' => $title,
                    'sha' => $sha,
                ];
            }
        }

        // Return chronological order (oldest -> newest) for visualization playback
        if ($format === 'gource') {
            return implode("\n", array_reverse($gourceLines));
        }

        return array_reverse($events);
    }

    /**
     * @return array<int, array<string, mixed>>|string|null
     */
    private function readCache(string $key): array|string|null
    {
        $file = "{$this->cacheDir}/{$key}.json";
        if (!is_file($file)) {
            return null;
        }

        if ((time() - filemtime($file)) > self::CACHE_TTL_SECONDS) {
            @unlink($file);
            return null;
        }

        $content = file_get_contents($file);
        if ($content === false) {
            return null;
        }

        $decoded = json_decode($content, true);
        return json_last_error() === JSON_ERROR_NONE ? $decoded : null;
    }

    /**
     * @param array<int, array<string, mixed>>|string $data
     */
    private function writeCache(string $key, array|string $data): void
    {
        $file = "{$this->cacheDir}/{$key}.json";
        file_put_contents($file, json_encode($data, JSON_UNESCAPED_SLASHES), LOCK_EX);
    }

    /**
     * @param array<string, mixed> $body
     */
    private function sendJson(int $statusCode, array $body): void
    {
        http_response_code($statusCode);
        echo json_encode($body, JSON_UNESCAPED_SLASHES | JSON_PRETTY_PRINT);
    }
}

$handler = new GitSproutRequestHandler();
$handler->handle();
