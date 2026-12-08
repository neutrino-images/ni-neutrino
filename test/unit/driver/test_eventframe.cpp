/*
 * test_eventframe.cpp - what the GUI loop makes of a message from the API as
 * it arrives on the event socket
 *
 * Copyright (C) 2026 Thilo Graf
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
 */

#include "support/catch.hpp"
#include "support/rcfixture.h"

#include <eventserver.h>
#include <neutrinoMessages.h>

#include <cstring>
#include <string>

#include <stdint.h>

#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

namespace {

// What a sender writes before it goes: the header, then as much of the body
// as it got out.
void sendFrame(unsigned eventID, unsigned initiatorID, unsigned dataSize,
	       const char *body, size_t bodyBytes)
{
	int s = socket(AF_UNIX, SOCK_STREAM, 0);
	REQUIRE(s >= 0);
	struct sockaddr_un a;
	memset(&a, 0, sizeof(a));
	a.sun_family = AF_UNIX;
	strncpy(a.sun_path, currentEventSocketPath(), sizeof(a.sun_path) - 1);
	REQUIRE(connect(s, (struct sockaddr *) &a, sizeof(a)) == 0);

	CEventServer::eventHead head;
	head.eventID = eventID;
	head.initiatorID = initiatorID;
	head.dataSize = dataSize;
	REQUIRE(write(s, &head, sizeof(head)) == (ssize_t) sizeof(head));
	if (bodyBytes != 0)
		REQUIRE(write(s, body, bodyBytes) == (ssize_t) bodyBytes);
	close(s);
}

} // namespace

// A message body as coreapi::osd::message() lays it out, under the number 7.
static std::string messageBody(char kind, const std::string &from, const std::string &text)
{
	std::string b(1, kind);
	const uint32_t id = 7;
	b.append((const char *) &id, sizeof(id));
	b += from;
	b += '\0';
	b += text;
	b += '\0';
	return b;
}

TEST_CASE("a message laid out as one is handed on", "[rcinput]")
{
	requireFreeEventSocket();
	CRCInput rc;

	const std::string body = messageBody(1, "Codex", "Hallo");
	sendFrame(NeutrinoMessages::EVT_API_MESSAGE, CEventServer::INITID_HTTPD, body.size(), body.data(), body.size());

	neutrino_msg_t got = 0;
	neutrino_msg_data_t gotdata = 0;
	rc.getMsg_ms(&got, &gotdata, 500);
	REQUIRE(got == NeutrinoMessages::EVT_API_MESSAGE);
	const char *data = (const char *) gotdata;
	uint32_t id = 0;
	memcpy(&id, data + 1, sizeof(id));
	CHECK(data[0] == 1);
	CHECK(id == 7);
	CHECK(std::string(data + 1 + sizeof(id)) == "Codex");
	CHECK(std::string(data + 1 + sizeof(id) + 6) == "Hallo");
	delete[] (unsigned char *) gotdata;
}

/* The reader finds the text behind the sender's zero byte, shows it up to its own, and
   has nothing else to go by: a body without the sender's, with a zero byte inside the
   text, with a kind it does not know, or empty never reaches it. */
TEST_CASE("a message not laid out as one is dropped", "[rcinput]")
{
	requireFreeEventSocket();
	CRCInput rc;

	std::string no_sender_end = messageBody(1, "", "");
	no_sender_end = no_sender_end.substr(0, 1 + sizeof(uint32_t)) + "Hallo" + std::string(1, '\0');
	const std::string bad_kind = messageBody(7, "Codex", "Hallo");
	const std::string zero_in_text = messageBody(1, "Codex", std::string("Hal\0lo", 6));
	const std::string empty;
	const std::string *bodies[] = { &no_sender_end, &bad_kind, &zero_in_text, &empty };
	for (size_t i = 0; i < 4; i++)
		sendFrame(NeutrinoMessages::EVT_API_MESSAGE, CEventServer::INITID_HTTPD,
			  bodies[i]->size(), bodies[i]->data(), bodies[i]->size());

	for (int i = 0; i < 4; i++)
	{
		neutrino_msg_t got = 0;
		neutrino_msg_data_t gotdata = 0;
		rc.getMsg_ms(&got, &gotdata, 500);
		CHECK(got != NeutrinoMessages::EVT_API_MESSAGE);
		if (got == NeutrinoMessages::EVT_API_MESSAGE)
			delete[] (unsigned char *) gotdata;
	}
}
