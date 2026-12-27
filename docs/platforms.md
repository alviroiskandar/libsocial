# Platforms

What libsocial knows of each platform: which links it takes, what the
platform serves without a login, where a post's data is found and which
quirks the module works around. How the modules work is in design.md
section 5, Platforms.

These files describe servers that others run and change. Every
statement in them was measured, not read in a document, and each file
ends with when and how. When a platform changes, its file is corrected
in the same series as the module.

## Files

- [Facebook](platforms/facebook.md): text, photo and video posts.
- [Instagram](platforms/instagram.md): photo and video posts.
- [Threads](platforms/threads.md): text, photo and video posts.
- [X](platforms/x.md): text, photo and video posts.
- [YouTube](platforms/youtube.md): videos, by way of yt-dlp.

Reddit was looked at and left out
([decision](design/decisions/2026-12-24-no-reddit.md)).

## Template

    # <Platform>

    <One paragraph: which posts are supported, in one sentence each for
    text, photos and videos.>

    ## Links

    <A table of the forms of links, and what each names. Which host
    names belong to the platform. How the module turns a link into the
    one it requests.>

    ## Access

    <What is served without a login and what is not. Which request
    headers are sent and what changes without them.>

    ## Pages

    <Which pages are requested. Where the post's data is, how the module
    recognizes the right object, and which look-alikes there are.>

    ## Media

    <Hosts, file types, sizes, how the best quality is found, how long
    the addresses work.>

    ## Missing posts

    <What the platform answers for a deleted, private or mistyped post,
    and which error it becomes.>

    ## Rate limits

    <What is known, or that nothing is.>

    ## Not supported

    <What the module leaves out, with the TODO item that is to add it.>

    ## Measurements

    <When it was measured, from what kind of connection, how often.>
