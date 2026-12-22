// SPDX-FileCopyrightText: 2021 XITRIX
// SPDX-License-Identifier: Apache-2.0

#include <aurore.hpp>

#include <cmath>

// Delta from touch starting point to current, when
// touch will be recognized as pan movement
#define MAX_DELTA_MOVEMENT 6

// Touch history limit which uses to calculate current pan speed
#define HISTORY_LIMIT 5

// Negative acceleration to calculate
// time to play acceleration animation
#define PAN_SCROLL_ACCELERATION -3000

namespace aurore
{

PanGestureRecognizer::PanGestureRecognizer(PanGestureEvent::Callback respond, PanAxis axis)
    : axis(axis)
{
    panEvent.subscribe(respond);
}

GestureState PanGestureRecognizer::recognitionLoop(TouchState touch, MouseState mouse, View* view, Sound* soundToPlay)
{
    if (!enabled)
        return GestureState::FAILED;

    TouchPhase phase = touch.phase;
    Point position   = touch.position;
    int fingerId     = touch.fingerId;

    if (phase == TouchPhase::NONE)
    {
        fingerId = 0;
        position = mouse.position;
        phase    = mouse.leftButton;
    }
    if (phase == TouchPhase::START)
        this->fromMouse = touch.phase == TouchPhase::NONE;

    // If not first touch frame and state is
    // INTERRUPTED or FAILED, stop recognition
    if (phase != TouchPhase::START)
    {
        if (this->state == GestureState::INTERRUPTED || this->state == GestureState::FAILED)
        {
            if (this->state != lastState)
                this->panEvent.fire(getCurrentStatus(), soundToPlay);

            lastState = this->state;
            return this->state;
        }
    }

    PanAcceleration acceleration {};
    switch (phase)
    {
        case TouchPhase::START:
            this->posHistory.clear();
            this->state         = GestureState::UNSURE;
            this->startPosition = position;
            this->position      = position;
            this->lastFingerId  = fingerId;
            this->panEvent.fire(getCurrentStatus(), soundToPlay);
            break;
        case TouchPhase::STAY:
        case TouchPhase::END:
            if (lastFingerId != fingerId)
            {
                this->state = GestureState::FAILED;
                lastState   = this->state;
                return this->state;
            }

            this->delta = this->position - position;

            this->position = position;

            // Check if pass any condition to set state START
            if (this->state == GestureState::UNSURE)
            {
                if (fabs(this->startPosition.x - position.x) > MAX_DELTA_MOVEMENT || fabs(this->startPosition.y - position.y) > MAX_DELTA_MOVEMENT)
                {
                    // The axis is judged on the whole move since the finger
                    // went down, not on this frame's step: a one-frame jitter
                    // across the axis must not decide for a long, straight drag
                    const float totalX = position.x - this->startPosition.x;
                    const float totalY = position.y - this->startPosition.y;
                    bool accepted      = false;
                    switch (axis)
                    {
                        case PanAxis::HORIZONTAL:
                            accepted = fabs(totalX) > fabs(totalY);
                            break;
                        case PanAxis::VERTICAL:
                            accepted = fabs(totalX) < fabs(totalY);
                            break;
                        case PanAxis::ANY:
                            accepted = true;
                            break;
                    }
                    Logger::verbose("Pan: total move ({}, {}) from start, last step ({}, {}), axis {}: {}", totalX, totalY, delta.x, delta.y, (int)axis, accepted ? "locked" : "not this axis yet");
                    if (accepted)
                    {
                        this->delta         = Point();
                        this->startPosition = position;
                        this->state         = GestureState::START;
                        Logger::debug("Pan: recognized on axis {} at ({}, {})", (int)axis, position.x, position.y);
                    }
                }
            }
            else
            {
                if (phase == TouchPhase::STAY)
                    this->state = GestureState::STAY;
                else
                    this->state = GestureState::END;
            }

            // If last touch frame, calculate acceleration

            // The speed comes from the samples' own clock, not from the frame
            // count over the averaged FPS, which is wrong when frames are uneven.
            if (this->state == GestureState::END && posHistory.size() >= 2 && posHistory.front().time > posHistory.back().time)
            {
                float time = (posHistory.front().time - posHistory.back().time) / 1000000.0f;

                float distanceX = posHistory.back().position.x - posHistory.front().position.x;
                float distanceY = posHistory.back().position.y - posHistory.front().position.y;

                float velocityX = distanceX / time;
                float velocityY = distanceY / time;
                if (panFactor > 0.0f)
                {
                    velocityX *= panFactor;
                    velocityY *= panFactor;
                }

                acceleration.velocity = Point(velocityX, velocityY);

                acceleration.time.x = -fabs(velocityX) / PAN_SCROLL_ACCELERATION;
                acceleration.time.y = -fabs(velocityY) / PAN_SCROLL_ACCELERATION;

                acceleration.distance.x = velocityX * acceleration.time.x / 2;
                acceleration.distance.y = velocityY * acceleration.time.y / 2;
            }

            if (this->state == GestureState::START || this->state == GestureState::STAY || this->state == GestureState::END)
            {
                PanGestureStatus state = getCurrentStatus();
                state.acceleration     = acceleration;
                this->panEvent.fire(state, soundToPlay);
            }

            break;
        case TouchPhase::NONE:
            this->state = GestureState::FAILED;
            break;
    }

    // Add current state to history
    posHistory.insert(posHistory.begin(), PanSample { this->position, getCPUTimeUsec() });
    while (posHistory.size() > HISTORY_LIMIT)
    {
        posHistory.pop_back();
    }

    lastState = this->state;
    return this->state;
}

PanGestureStatus PanGestureRecognizer::getCurrentStatus()
{
    return PanGestureStatus {
        .state         = this->state,
        .position      = this->position,
        .startPosition = this->startPosition,
        .delta         = this->delta,
        .mouse         = this->fromMouse,
    };
}

};
