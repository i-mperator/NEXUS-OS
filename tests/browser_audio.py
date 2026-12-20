"""Run the browser's real Web Audio graph without routing it to a host device."""


def configure_audio(page, *, denied=False):
    if denied:
        page.add_init_script("""
        window.opens=0
        window.AudioContext=class { constructor(){throw Error('disabled')} }
        """)
        return
    page.add_init_script("""
    window.opens=0
    window.AudioContext=class extends window.AudioContext {
        constructor(options) {
            super({...options, sinkId:{type:'none'}})
            window.testAudio=this
            window.opens++
        }
    }
    """)


def check_audio_clock(page):
    """An enabled button alone cannot show whether the browser is playing."""
    start = page.evaluate('window.testAudio.currentTime')
    page.wait_for_function(
        """before => window.testAudio.state==='running'
          && window.testAudio.sinkId.type==='none'
          && window.testAudio.currentTime>before""",
        arg=start)
