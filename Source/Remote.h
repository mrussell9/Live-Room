#pragma once

#include "Engine.h"

//==============================================================================
/** The phone remote. A small web server inside Live Room: any phone on the same network opens its
    address, picks who they are, and controls that person's instruments and monitor mix.

    Phones ask for the state of the band a few times a second and send short commands back. The engine
    is only ever touched on the message thread: the state is prepared there and handed to the server
    threads as text, and commands are passed back to it the same way.
*/
class Remote final : private Thread,
                     private Timer
{
public:
    explicit Remote (Engine&);
    ~Remote() override;

    bool isRunning() const             { return boundPort != 0; }
    String address() const;            // e.g. "http://192.168.1.20:8750", or empty with no network

    /*  This copy of Live Room is a "room" that phones join. Rooms announce themselves on the network, so a
        phone in one can see the others and move between them. A room can be kept out of that list (private:
        reachable only by its address or QR code), and can ask for a password before letting a phone in.
    */
    String roomName() const;
    bool isListed() const;
    bool hasPassword() const;
    void setRoomName (const String&);
    void setListed (bool);
    void setPassword (const String&);  // empty removes it

    struct OtherRoom { String name, url; bool locked = false; };
    Array<OtherRoom> otherRooms() const;   // the listed rooms on this network, apart from this one

    /** How many phones have been in touch in the last `seconds` (this computer's own requests are not counted). */
    int phonesSeen (double seconds = 10.0) const;

private:
    void run() override;
    void timerCallback() override;
    void serve (StreamingSocket&);
    void answer (StreamingSocket&);
    String describeBand() const;
    static String describePlugin (Engine&, int memberId, bool full);
    static void apply (Engine&, const var& command);

    Engine& engine;
    StreamingSocket listener;
    ThreadPool pool { 8 };
    CriticalSection stateLock;
    String state { "{}" };
    int boundPort = 0;

    // --- the room's own settings (kept in room.xml), guarded because server threads read them
    void loadRoom();
    void saveRoom() const;
    void announce();                   // starts, changes or stops telling the network about this room
    String describeRoom() const;
    bool keyIsGood (const String& key) const;
    String keyFor (const String& password) const;
    File roomFile() const              { return engine.dataFolder().getChildFile ("room.xml"); }

    CriticalSection roomLock;
    String roomTitle, salt, passwordHash;   // an empty hash means no password
    String roomId;                          // fixed for the life of the room, so a phone can tell one room from another
    bool listed = true;
    std::unique_ptr<NetworkServiceDiscovery::Advertiser> advertiser;
    void* bonjour = nullptr;           // the same announcement made the way phones' apps look for it (Bonjour)
    std::unique_ptr<NetworkServiceDiscovery::AvailableServiceList> rooms;

    void note (const String& line);
    void seen (const String& address);
    CriticalSection logLock;
    StringArray recent;
    std::map<String, Time> lastSeen;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Remote)
};
