/*
 * test_hbbtv.cpp - the media of the HbbTV browser: who may drive it, and what reaches the player
 *
 * Copyright (C) 2026 NI-Team
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
 */

#include "support/catch.hpp"
#include "support/fakes.h"
#include "support/answers.h"

#include "coreapi/base/deps.h"

#include "httpd/endpoint.h"
#include "httpd/endpoints.h"
#include "httpd/router.h"

#include <map>
#include <string>
#include <vector>

namespace
{

/* The player below the browser, as a record of what reached it. Every call is
   written down in the order it came, so a route that called the wrong one, or
   one more than it should, shows as a different list. */
struct FakeHbbtvMedia : coreapi::HbbtvMedia
{
	std::vector<std::string> calls;
	std::string url;
	int start_ms;
	int position_ms;
	int placed[6];
	coreapi::HbbtvMediaState now;

	FakeHbbtvMedia() : start_ms(-1), position_ms(-1)
	{
		for (int i = 0; i < 6; ++i)
			placed[i] = -1;
		now.state = "playing";
		now.position_ms = 61000;
		now.duration_ms = 1800000;
	}

	coreapi::Status play(const std::string &u, int start)
	{
		calls.push_back("play");
		url = u;
		start_ms = start;
		return coreapi::Status::Ok;
	}
	void pause() { calls.push_back("pause"); }
	void resume() { calls.push_back("resume"); }
	void seek(int position) { calls.push_back("seek"); position_ms = position; }
	void stop() { calls.push_back("stop"); }
	void window(int x, int y, int w, int h, int pw, int ph)
	{
		calls.push_back("window");
		const int v[6] = { x, y, w, h, pw, ph };
		for (int i = 0; i < 6; ++i)
			placed[i] = v[i];
	}
	coreapi::HbbtvMediaState status() { return now; }
};

struct InstalledHbbtvMedia
{
	explicit InstalledHbbtvMedia(FakeHbbtvMedia *m) { coreapi::setHbbtvMedia(m); }
	~InstalledHbbtvMedia() { coreapi::setHbbtvMedia(NULL); }
};

struct ShippedRoutes
{
	ShippedRoutes() { httpd::setRoutesForTest(NULL); }
	~ShippedRoutes() { httpd::setRoutesForTest(NULL); }
};

httpd::Response ask(httpd::Method m, const std::string &path, const std::string &body,
                    const std::string &peer, const std::string &scope = std::string())
{
	return httpd::dispatch(m, path, std::string(), body, peer, httpd::AuthLevel::Write,
	                       std::string(), std::string(), std::string(), scope);
}

bool has(const std::string &body, const char *piece)
{
	return body.find(piece) != std::string::npos;
}

struct Route
{
	httpd::Method method;
	const char *path;
	const char *body;
};

// Every route of the group, each with a body it would take.
const Route kRoutes[] = {
	{ httpd::Method::Get, "/api/v1/hbbtv", "" },
	{ httpd::Method::Post, "/api/v1/hbbtv/play", "{\"url\":\"http://media.example.org/a.mp4\"}" },
	{ httpd::Method::Post, "/api/v1/hbbtv/pause", "" },
	{ httpd::Method::Post, "/api/v1/hbbtv/resume", "" },
	{ httpd::Method::Post, "/api/v1/hbbtv/seek", "{\"position\":5000}" },
	{ httpd::Method::Post, "/api/v1/hbbtv/stop", "" },
	{ httpd::Method::Post, "/api/v1/hbbtv/window",
	  "{\"x\":0,\"y\":0,\"width\":640,\"height\":360,\"page_width\":1280,\"page_height\":720}" },
};
const size_t kRouteCount = sizeof(kRoutes) / sizeof(kRoutes[0]);

} // namespace

/* The pages the browser shows come from the internet, so another machine on the
   network is refused on every route, whatever it was granted, and the player is
   never reached. */
TEST_CASE("another machine is refused on every route of the HbbTV media", "[hbbtv]")
{
	ShippedRoutes shipped;
	InstalledDependencies deps;
	FakeHbbtvMedia media;
	InstalledHbbtvMedia installed(&media);

	for (size_t i = 0; i < kRouteCount; ++i)
	{
		INFO(kRoutes[i].path);
		const httpd::Response r = ask(kRoutes[i].method, kRoutes[i].path, kRoutes[i].body, "192.168.1.9");
		CHECK(r.code == 403);
		CHECK(has(r.body, "not-from-this-box"));
	}
	CHECK(media.calls.empty());
}

/* A token scoped to another part of the box is worth nothing here, even from the
   box itself: a token is held to its scope, and this group is not that scope. */
TEST_CASE("a token scoped elsewhere does not drive the HbbTV media", "[hbbtv]")
{
	ShippedRoutes shipped;
	InstalledDependencies deps;
	FakeHbbtvMedia media;
	InstalledHbbtvMedia installed(&media);

	const httpd::Response r = ask(httpd::Method::Post, "/api/v1/hbbtv/stop", "", "127.0.0.1", "storage");
	CHECK(r.code == 403);
	CHECK(has(r.body, "not-from-this-box"));
	CHECK(media.calls.empty());

	const httpd::Response own = ask(httpd::Method::Post, "/api/v1/hbbtv/stop", "", "127.0.0.1", "hbbtv");
	CHECK(own.code == 204);
	REQUIRE(media.calls.size() == 1);
	CHECK(media.calls[0] == "stop");
}

TEST_CASE("the box itself drives the HbbTV media and reads where it stands", "[hbbtv]")
{
	ShippedRoutes shipped;
	InstalledDependencies deps;
	FakeHbbtvMedia media;
	InstalledHbbtvMedia installed(&media);

	for (size_t i = 0; i < kRouteCount; ++i)
	{
		INFO(kRoutes[i].path);
		const httpd::Response r = ask(kRoutes[i].method, kRoutes[i].path, kRoutes[i].body, "127.0.0.1", "hbbtv");
		CHECK(r.code == (kRoutes[i].method == httpd::Method::Get ? 200 : 204));
		if (kRoutes[i].method == httpd::Method::Get)
			CHECK(r.body == "{\"state\":\"playing\",\"position\":61000,\"duration\":1800000}");
	}

	const char *const meant[] = { "play", "pause", "resume", "seek", "stop", "window" };
	REQUIRE(media.calls.size() == sizeof(meant) / sizeof(meant[0]));
	for (size_t i = 0; i < media.calls.size(); ++i)
		CHECK(media.calls[i] == meant[i]);
	CHECK(media.url == "http://media.example.org/a.mp4");
	CHECK(media.start_ms == 0);
	CHECK(media.position_ms == 5000);
	const int window[6] = { 0, 0, 640, 360, 1280, 720 };
	for (int i = 0; i < 6; ++i)
		CHECK(media.placed[i] == window[i]);
}

TEST_CASE("a stream that is not an http or https address is not played", "[hbbtv]")
{
	ShippedRoutes shipped;
	InstalledDependencies deps;
	FakeHbbtvMedia media;
	InstalledHbbtvMedia installed(&media);

	const httpd::Response r = ask(httpd::Method::Post, "/api/v1/hbbtv/play",
	                              "{\"url\":\"file:///etc/passwd\"}", "127.0.0.1", "hbbtv");
	CHECK(r.code == 400);
	CHECK(has(r.body, "bad-string"));
	CHECK(media.calls.empty());
}

// What the document hands a client to send is what the routes take.
TEST_CASE("the HbbTV media take the bodies the document gives as examples", "[hbbtv]")
{
	ShippedRoutes shipped;
	InstalledDependencies deps;
	FakeHbbtvMedia media;
	InstalledHbbtvMedia installed(&media);

	const std::map<std::string, std::string> none;
	CHECK(sendBodyExample("POST", "/api/v1/hbbtv/play", none) == 204);
	CHECK(sendBodyExample("POST", "/api/v1/hbbtv/seek", none) == 204);
	CHECK(sendBodyExample("POST", "/api/v1/hbbtv/window", none) == 204);
	CHECK(media.url == "https://media.example.org/clip/master.m3u8");
	CHECK(media.placed[4] == 1280);
}
