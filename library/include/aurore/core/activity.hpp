// SPDX-FileCopyrightText: 2020 natinusala
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <aurore/core/observable.hpp>
#include <aurore/core/view.hpp>

#include <unordered_map>

namespace aurore
{

/// In an Activity's class: its content is the XML file of the resources
/// `x` ("activity/main.xml", under resources/xml/).
#define CONTENT_FROM_XML_RES(x) \
    aurore::View* createContentView() override { return aurore::View::createFromXMLResource(x); }
/// The same from the XML file at the path `x`.
#define CONTENT_FROM_XML_FILE(x) \
    aurore::View* createContentView() override { return aurore::View::createFromXMLFile(x); }
/// The same from the XML text `x`.
#define CONTENT_FROM_XML_STR(x) \
    aurore::View* createContentView() override { return aurore::View::createFromXMLString(x); }

/// An activity is a "screen" of your app in which the library adds
/// the UI components. The app is made of a stack of activities, each activity
/// containing a views tree.
///
/// Application::pushActivity() takes the activity and deletes it when it is
/// popped; the activity owns its content view.
class Activity
{
  public:
    /// An activity whose content comes from createContentView() when it is pushed.
    Activity();
    /// An activity showing `view` (it then owns it).
    Activity(View* view);
    /// Frees the content view (at the end of the frame).
    virtual ~Activity();

    /**
     * Sets the content view of this activity, aka
     * the root view of the tree.
     *
     * When the activity is pushed, setContentView() is
     * automatically called with the result of createContentView().
     * As such, you should override createContentView() if you want
     * to use XML in your activity.
     */
    void setContentView(View* view);

    /// Sets the content view as setContentView() does, but gives the previous
    /// one back instead of deleting it: detached from the activity, still
    /// "appeared" (no willDisappear), for the caller to put back or delete.
    View* swapContentView(View* view);

    /**
     * Called when the activity is created. Should return the activity content view, if any.
     *
     * Returning nullptr means the content is not known when the activity is created.
     *
     * You can use View::createFromXMLFile(), View::createFromXMLResource() and View::createFromXMLString() to load
     * a view from respectively an XML file path, an XML name in the resources/xml romfs directory and an XML string.
     *
     * The CONTENT_FROM_XML_FILE, CONTENT_FROM_XML_RES, CONTENT_FROM_XML_STR macros
     * are made to make this process simpler: just use them in the public block of your activity
     * header and it will override createContentView() with the right code for you.
     *
     * The onContentAvailable() method will be called once the content has been created, so that
     * you can get the references to the activity views (by id).
     */
    virtual View* createContentView();

    /**
     * Called when the content view is created, so that
     * you can get the references to the activity views (by id).
     */
    virtual void onContentAvailable() {};

    /// The root of the activity's views, nullptr before it is set.
    View* getContentView();

    /// What the activity shows on a screen to look at, above its content:
    /// the New 3DS's top screen (aurore/core/top_screen.hpp). The activity
    /// owns it, and frees the one it replaces; without one (nullptr, the
    /// default) the screen shows TopScreenHeader. It is laid out at the
    /// screen's size and drawn there only: no focus nor touch goes to it.
    void setTopScreenView(View* view);
    View* getTopScreenView() { return this->topScreenView; }

    /**
     * Counts the content views set (setContentView): what views were bound
     * to (AURORE_BIND) is looked up again in a content made anew.
     */
    unsigned getContentGeneration() const { return this->contentGeneration; }

    /**
     * Returns the view with the corresponding id, or nullptr
     * if it hasn't been found in the activity.
     */
    View* getView(const std::string& id);

    /**
     * A data model for the XML bindings of this activity's views
     * (bind="text: name.key"), looked up before the application's
     * (Application::registerModel). Register it before the content view is
     * set (in the constructor); the model must outlive the activity.
     */
    void registerModel(const std::string& name, DataModel* model);
    void unregisterModel(const std::string& name);
    DataModel* getModel(const std::string& name);

    /**
     * Resizes the activity to fit the window. Called when the activity
     * is created and when the window is resized (Switch dock counts as window resize).
     */
    void resizeToFitWindow();

    /**
     * The content view and the views in it take the safe area
     * (Application::getSafeArea, Box::setSafeArea). Called with
     * resizeToFitWindow() and when the safe area changes.
     */
    void applySafeArea();

    /**
     * Returns the duration of the activity show / hide animation.
     */
    virtual float getShowAnimationDuration(TransitionAnimation animation);

    /**
     * Is this activity translucent, aka can we see the
     * activities under it in the stack?
     */
    virtual bool isTranslucent();

    /// Passed on to the content view when the activity is shown.
    virtual void willAppear(bool resetState = false);
    /// Passed on to the content view when the activity is hidden or popped.
    virtual void willDisappear(bool resetState = false);
    /// Another activity was pushed over this one.
    virtual void onPause() { }
    /// The activity over this one was popped: it is on top again.
    virtual void onResume() { }

    /**
     * If set to true, will force the activity to be translucent.
     */
    void
    setInFadeAnimation(bool translucent);

    /**
     * Shows the activity with a fade in animation, or no animation at all.
     */
    void show(std::function<void(void)> cb, bool animate, float animationDuration);

    /**
     * Hides the activity with a fade in animation, or no animation at all.
     */
    void hide(std::function<void(void)> cb, bool animate, float animationDuration);

    /// Whether hide() hid the content view.
    bool isHidden();

    /**
     * Registers an action with the given parameters on the content view. The listener will be fired
     * when the user presses the key.
     *
     * The listener should return true if the action was consumed, false otherwise.
     * The sound will only be played if the listener returned true.
     *
     * A hidden action will not show up in the bottom-right hints.
     *
     * Must be called after the content view is set.
     *
     * Returns the identifier for the action, so it can be unregistered later on. Returns ACTION_NONE if the
     * action was not registered.
     */
    ActionIdentifier registerAction(const std::string& hintText, enum ControllerButton button, const ActionListener& actionListener, bool hidden = false, bool allowRepeating = false, enum Sound sound = SOUND_NONE);

    /// The same on a keyboard key, on the content view.
    ActionIdentifier registerAction(AuroreKeyCombination key, const ActionListener& actionListener, bool allowRepeating = false);

    /**
     * Unregisters an action with the given identifier on the content view.
     *
     * Must be called after the content view is set.
     */
    void unregisterAction(ActionIdentifier identifier);

    /**
     * Registers an action to exit the application with the default button BUTTON_START.
     *
     * Must be called after the content view is set.
     *
     * Returns the identifier for the action, so it can be unregistered later on. Returns ACTION_NONE if the
     * action was not registered.
     */
    ActionIdentifier registerExitAction(enum ControllerButton button = aurore::BUTTON_START);

    /// Resizes the activity to the window (resizeToFitWindow()).
    void onWindowSizeChanged();

    /// The view the focus goes to when the activity is shown: the content view's default.
    View* getDefaultFocus();

    /// The content view's opacity.
    void setAlpha(float alpha);

  private:
    std::unordered_map<std::string, DataModel*> models;
    View* constructorView      = nullptr;
    View* contentView          = nullptr;
    View* topScreenView        = nullptr;
    unsigned contentGeneration = 0;
};

} // namespace aurore
