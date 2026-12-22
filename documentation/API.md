# REST API

Base URL: `http://<device>/api`. Bodies and responses are JSON. Request bodies are limited to 8 KB. Times are Unix seconds (UTC).

## Authentication

1. `POST /login` with `{"password": "..."}` and any `X-CSRF-Token` header. The response sets an HttpOnly `sid` cookie and returns `{"csrf": "..."}`.
2. Send the cookie with every request, and send the `csrf` value as `X-CSRF-Token` with every POST, PUT and DELETE.

Sessions end after 30 minutes without a request, or after 12 hours. Five wrong passwords lock sign-in for 30 seconds, doubling with each further failure up to 16 minutes. Requests from outside private address ranges are refused.

Errors return `{"error": "..."}` with 400 (invalid value), 401 (sign in), 403 (token or network), 404, 405, 409 (limit reached), 413 (too large) or 429 (locked).

## Endpoints

| Method | Path | Purpose |
|---|---|---|
| POST | `/login`, `/logout` | Start or end a session |
| GET | `/session` | CSRF token for the current session |
| GET | `/status` | Overview |
| GET, PUT | `/personality` | Mood settings. PUT also accepts `expression` |
| GET, PUT | `/touch`, `/clock`, `/display`, `/dates` | Settings |
| GET, PUT | `/battery` | Reading and history; warning thresholds |
| GET, PUT | `/hydration` | Settings and time left |
| POST | `/hydration/drink`, `/hydration/snooze` | Answer the reminder |
| GET, PUT | `/sleep` | Settings and state |
| POST | `/sleep/now`, `/sleep/wake` | Manual sleep |
| GET | `/productivity` | Timers and daily statistics |
| POST | `/productivity/start`, `/productivity/stop` | `type`: `pomodoro`, `stopwatch`, `countdown` (with `seconds`) or `focus`. Stop also accepts `stopwatchReset` |
| GET, PUT | `/productivity/config` | Durations |
| GET, POST | `/reminders` | List or create |
| PUT, DELETE | `/reminders/{id}` | Update the fields sent, or delete |
| POST | `/reminders/{id}/action` | `action`: `acknowledge`, `dismiss`, `snooze` (with `snoozeMin`) or `complete` |
| GET | `/cve` | Alert history |
| GET, PUT | `/cve/config` | Interval, API key and watchlist |
| POST | `/cve/sync` | Check now |
| POST | `/cve/ack` | `{"id": "CVE-..."}` or `{"all": true}` |
| POST | `/celebrate`, `/notifications/clear` | |
| GET | `/system` | Diagnostics |
| GET, PUT | `/system/backup` | Export or restore settings, without secrets |
| PUT | `/system/password` | `current` and `next` |
| POST | `/system/restart` | Restart |
| GET, POST | `/setup` | Wi-Fi setup. Only over PIKACHU-SETUP |

## Reminder

```json
{
  "title": "Stand-up",
  "description": "Room 4",
  "scheduledAt": 1798000000,
  "recurrence": "weekly",
  "weekdays": 62,
  "everyMin": 0,
  "meeting": true,
  "leadMin": 5,
  "enabled": true
}
```

`recurrence` is `once`, `daily`, `weekly` or `custom`. `weekdays` is a bit mask in which 1 is Sunday and 64 is Saturday, so 62 is Monday to Friday. `everyMin` applies to `custom` and must be at least 5.
