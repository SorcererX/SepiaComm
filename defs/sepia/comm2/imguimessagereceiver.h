#ifndef SEPIA_COMM2_IMGUI_MESSAGE_RECEIVER_H
#define SEPIA_COMM2_IMGUI_MESSAGE_RECEIVER_H
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <sepia/comm2/observerall.h>
#include <sepia/comm2/receiver.h>
#include <thread>
#include <zmq.hpp>

namespace sepia::comm2
{
    // Receives messages for an immediate-mode GUI loop (e.g. Dear ImGui with GLFW), like QtMessageReceiver does for
    // Qt: call poll() once per frame on the GUI thread, and the observer gets the messages there.
    //
    // Optionally a_wake is called (from a helper thread) when messages arrive, so a loop that sleeps in e.g.
    // glfwWaitEventsTimeout() handles them at once: pass []{ glfwPostEmptyEvent(); }. The helper thread only
    // watches the socket's file descriptor; the socket itself is used on the GUI thread only.
    class ImGuiMessageReceiver
    {
    public:
        explicit ImGuiMessageReceiver( ObserverAll* a_observer, std::function< void() > a_wake = {} )
            : m_receiver( a_observer, 0 ) // non-blocking
            , m_wake( std::move( a_wake ) )
        {
            if( m_wake )
            {
                m_fd = m_receiver.getSocketFileDescriptor();
                m_thread = std::thread( [ this ]
                { watch(); } );
            }
        }

        ~ImGuiMessageReceiver()
        {
            if( m_thread.joinable() )
            {
                m_stop = true;
                m_polled.notify_all();
                m_thread.join();
            }
        }

        ImGuiMessageReceiver( const ImGuiMessageReceiver& ) = delete;
        ImGuiMessageReceiver& operator=( const ImGuiMessageReceiver& ) = delete;

        // Hands all waiting messages to the observer. Call it on the GUI thread, once per frame.
        void poll()
        {
            while( m_receiver.getHaveMessagesAvailable() )
            {
                m_receiver.exec();
            }

            {
                std::lock_guard< std::mutex > lock( m_mutex );
                m_wakePending = false;
            }

            m_polled.notify_all();
        }

    private:
        void watch()
        {
            while( !m_stop )
            {
                // zmq_poll() takes the descriptor on every platform (on Windows it is a socket).
                zmq::pollitem_t watched{ nullptr, static_cast< zmq::fd_t >( m_fd ), ZMQ_POLLIN, 0 };
                try
                {
                    if( zmq::poll( &watched, 1, std::chrono::milliseconds( 100 ) ) <= 0 || !( watched.revents & ZMQ_POLLIN ) )
                    {
                        continue;
                    }
                }
                catch( const zmq::error_t& )
                {
                    // Interrupted: the loop checks again.
                    continue;
                }

                // The descriptor stays readable until the GUI thread has checked the socket (it is edge-triggered
                // in ZeroMQ's sense), so wake the loop once and wait for that check instead of waking it again.
                std::unique_lock< std::mutex > lock( m_mutex );
                m_wakePending = true;
                m_wake();
                m_polled.wait_for( lock, std::chrono::milliseconds( 100 ), [ this ]
                { return !m_wakePending || m_stop; } );
            }
        }

        Receiver m_receiver;
        std::function< void() > m_wake;
        int m_fd = -1;
        std::atomic_bool m_stop{ false };
        std::mutex m_mutex;
        std::condition_variable m_polled;
        bool m_wakePending = false;
        std::thread m_thread;
    };
}

#endif // SEPIA_COMM2_IMGUI_MESSAGE_RECEIVER_H
