"""Build the offline assembly viewer from Assembly.glb. Run after generating parts."""
from base64 import b64encode
from pathlib import Path

HERE = Path(__file__).resolve().parent
CASE = HERE.parent


def render(source, destination):
    html = (HERE / 'preview.html.in').read_text()
    data = b64encode(source.read_bytes()).decode('ascii')
    destination.write_text(html.replace('/*GLB*/', data))


if __name__ == '__main__':
    render(CASE / 'Assembly.glb', CASE / 'Preview.html')
