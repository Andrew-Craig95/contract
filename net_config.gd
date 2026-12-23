extends RefCounted
## Process-local launch configuration; no autoload or public matchmaking.
static var mode := "practice"
static var address := "127.0.0.1"
static var port := 7000
static var args_read := false

static func from_args() -> void:
	if args_read:
		return
	args_read = true
	for arg in OS.get_cmdline_user_args():
		if arg == "--host":
			mode = "host"
		elif arg.begins_with("--host="):
			mode = "host"
			port = clampi(int(arg.trim_prefix("--host=")), 1024, 65535)
		elif arg.begins_with("--join="):
			mode = "join"
			var pieces := arg.trim_prefix("--join=").rsplit(":", true, 1)
			address = pieces[0]
			if pieces.size() > 1:
				port = clampi(int(pieces[1]), 1024, 65535)
